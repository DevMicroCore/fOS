#include "FosCamera.h"
#include <Arduino.h>
#include "sdkconfig.h"
#if defined(CONFIG_ESP_VIDEO_ENABLE_MIPI_CSI_VIDEO_DEVICE) && CONFIG_ESP_VIDEO_ENABLE_MIPI_CSI_VIDEO_DEVICE
#include <ESP_Video.h>
#include <esp_video_device.h>
#include <atomic>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include "board_touch.h"
#include "fapp/FAppPhoto.h"

// Worker owns the camera and its driver buffers. It never accesses SD or LVGL.
// Closing an app immediately prevents further UI/SD access; cleanup occurs in the worker.
namespace {
#define CAM_IDLE 0
#define CAM_STARTING 1
#define CAM_STREAMING 2
#define CAM_ERROR 3
#define CAM_STOPPING 4
#define CAM_MAX_WIDTH 4096u
#define CAM_MAX_HEIGHT 4096u
#define CAM_MAX_PIXELS (4096u*2160u)
static std::atomic<byte> state{CAM_IDLE};
static std::atomic<bool> stopRequested{false};
static SemaphoreHandle_t frameLock=nullptr;
static uint16_t *latest=nullptr;
static uint16_t frameW=0,frameH=0;
static uint32_t lastFrame=0;
static bool frameReady=false;
static void cameraTask(void *) {
  bool failed=false;
  {
    ESPVideoClass video;
    ESPVideoCamConfigClass camera;
    ESPVideoCSIConfigClass csi;
    ESPVideoCaptureDevClass capture;
    auto bus=board_i2c_bus();
    if(!bus || !camera.begin(bus,100000) || !csi.begin(camera) || !video.begin(csi) ||
       !capture.begin(ESP_VIDEO_MIPI_CSI_DEVICE_NAME,2) || !capture.setFormat(ESP_VIDEO_FORMAT_RGB565) || !capture.startCapture()) failed=true;
    else {
      const uint32_t w=capture.getWidth(),h=capture.getHeight();
      if(!w || !h || w>CAM_MAX_WIDTH || h>CAM_MAX_HEIGHT || w*h>CAM_MAX_PIXELS) failed=true;
      else {
        xSemaphoreTake(frameLock,portMAX_DELAY);
        latest=static_cast<uint16_t*>(heap_caps_malloc(size_t(w)*h*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        frameW=w; frameH=h; frameReady=false;
        xSemaphoreGive(frameLock);
        if(!latest) failed=true;
        else {
          byte errors=0;
          while(!stopRequested.load()) {
            {
              auto frame=capture.captureBuffer();
              if(frame.valid() && frame.data() && frame.getWidth()==w && frame.getHeight()==h && frame.size()>=size_t(w)*h*2) {
                errors=0;
                if(xSemaphoreTake(frameLock,0)==pdTRUE) {
                  memcpy(latest,frame.data(),size_t(w)*h*2);lastFrame=millis();frameReady=true;
                  xSemaphoreGive(frameLock);
                  byte expected=CAM_STARTING;
                  state.compare_exchange_strong(expected,CAM_STREAMING);
                }
              } else if(++errors>=10) {failed=true;break;}
            }
            vTaskDelay(pdMS_TO_TICKS(20));
          }
        }
      }
    }
    // RAII: capture is destroyed before video, releasing driver resources.
  }
  xSemaphoreTake(frameLock,portMAX_DELAY);
  heap_caps_free(latest);latest=nullptr;frameReady=false;frameW=frameH=0;
  xSemaphoreGive(frameLock);
  if(failed && !stopRequested.load()) {Serial.println("[CAM] CSI initialization/capture failed");state.store(CAM_ERROR);}
  else state.store(CAM_IDLE);
  vTaskDelete(nullptr);
}
}
bool fosCameraOpen() {
  const byte s=state.load();
  if(s==CAM_STARTING || s==CAM_STREAMING) return true;
  if(s==CAM_STOPPING) return false;
  if(!frameLock) frameLock=xSemaphoreCreateMutex();
  if(!frameLock) return false;
  stopRequested.store(false);state.store(CAM_STARTING);
  if(xTaskCreate(cameraTask,"fos-camera",8192,nullptr,3,nullptr)!=pdPASS) {state.store(CAM_ERROR);return false;}
  return true;
}
int8_t fosCameraPreview(lv_obj_t *canvas) {
  const byte s=state.load();
  if(s==CAM_ERROR || s==CAM_IDLE || s==CAM_STOPPING) return -1;
  if(s!=CAM_STREAMING || xSemaphoreTake(frameLock,0)!=pdTRUE) return 0;
  if (!frameReady || uint32_t(millis()-lastFrame)>2000u) { xSemaphoreGive(frameLock); return -1; }
  FAppPhoto::Target t={}; bool ok=t.init(canvas,frameW,frameH);
  if(ok) {
    for(uint16_t y=0;y<t.dh;++y) {
      const uint16_t *row=latest+size_t(uint32_t(y)*frameH/t.dh)*frameW;
      for(uint16_t x=0;x<t.dw;++x) t.put(x,y,row[uint32_t(x)*frameW/t.dw]);
    }
    t.finish();
  }
  xSemaphoreGive(frameLock); return ok?1:0;
}
bool fosCameraSave(fs::FS &fs,const char *path) {
  if(state.load()!=CAM_STREAMING || fs.exists(path) || xSemaphoreTake(frameLock,pdMS_TO_TICKS(100))!=pdTRUE) return false;
  bool ok=false;
  if(frameReady && latest && uint32_t(millis()-lastFrame)<2000u) {
    // 24-bit BMP, native sensor resolution, one reusable line buffer.
    const uint32_t pitch=(uint32_t(frameW)*3+3)&~3u;
    byte *row=static_cast<byte*>(heap_caps_malloc(pitch,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(row) {
      fs::File file=fs.open(path,FILE_WRITE);
      if(file) {
        byte hdr[54]={};hdr[0]='B';hdr[1]='M';FAppPhoto::put32(hdr+2,54+pitch*frameH);FAppPhoto::put32(hdr+10,54);FAppPhoto::put32(hdr+14,40);FAppPhoto::put32(hdr+18,frameW);FAppPhoto::put32(hdr+22,frameH);FAppPhoto::put16(hdr+26,1);FAppPhoto::put16(hdr+28,24);FAppPhoto::put32(hdr+34,pitch*frameH);
        ok=file.write(hdr,sizeof(hdr))==sizeof(hdr);
        for(uint16_t y=frameH;y>0 && ok;--y) {
          const uint16_t *src=latest+size_t(y-1)*frameW;
          memset(row,0,pitch);
          for(uint16_t x=0;x<frameW;++x) {const uint16_t p=src[x];byte r=(p>>11)&31,g=(p>>5)&63,b=p&31;row[x*3]=(b<<3)|(b>>2);row[x*3+1]=(g<<2)|(g>>4);row[x*3+2]=(r<<3)|(r>>2);}
          ok=file.write(row,pitch)==pitch;
        }
        file.close();if(!ok) fs.remove(path);
      }
      heap_caps_free(row);
    }
  }
  xSemaphoreGive(frameLock);return ok;
}
void fosCameraClose() {
  byte s=state.load();
  while (s==CAM_STARTING || s==CAM_STREAMING) {
    if (state.compare_exchange_weak(s,CAM_STOPPING)) {stopRequested.store(true);return;}
  }
  if(s==CAM_ERROR) state.compare_exchange_strong(s,CAM_IDLE);
}
#else
// A core without ESP_Video/CSI can still run the gallery. No simulated camera.
bool fosCameraOpen(){Serial.println("[CAM] ESP_Video MIPI-CSI unavailable in this Arduino core");return false;}
int8_t fosCameraPreview(lv_obj_t *){return -1;}
bool fosCameraSave(fs::FS &,const char *){return false;}
void fosCameraClose(){}
#endif
