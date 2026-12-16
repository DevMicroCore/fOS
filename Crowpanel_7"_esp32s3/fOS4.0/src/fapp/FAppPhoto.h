#pragma once
#include <Arduino.h>
#include <FS.h>
#include <lvgl.h>
#include <esp_heap_caps.h>
#include "photo_decoder/tjpgd.h"

// A single destination canvas in PSRAM, no full decoded image allocation.
namespace FAppPhoto {
#define FOS_PHOTO_MAX_DIM 8192u
#define FOS_PHOTO_JPEG_WORK 8192u
struct Target {
  lv_obj_t *obj;
  uint16_t *pixels;
  uint16_t w,h,stride,sw,sh,dw,dh,x,y;
  bool init(lv_obj_t *o, uint16_t srcW, uint16_t srcH) {
    if (!srcW || !srcH) return false;
    obj=o;
#if LVGL_VERSION_MAJOR >= 9
    auto *buf=lv_canvas_get_draw_buf(o);
    if (!buf || buf->header.cf != LV_COLOR_FORMAT_RGB565) return false;
    pixels=reinterpret_cast<uint16_t*>(buf->data); w=buf->header.w; h=buf->header.h; stride=buf->header.stride/2;
#else
    auto *buf=lv_canvas_get_img(o);
    if (!buf || sizeof(lv_color_t)!=2 || buf->header.cf!=LV_IMG_CF_TRUE_COLOR) return false;
    pixels=reinterpret_cast<uint16_t*>(const_cast<uint8_t*>(buf->data)); w=buf->header.w; h=buf->header.h; stride=w;
#endif
    if (!pixels || !w || !h || stride<w) return false;
    sw=srcW; sh=srcH;
    if (uint32_t(w)*sh <= uint32_t(h)*sw) { dw=w; dh=uint32_t(w)*sh/sw; }
    else { dh=h; dw=uint32_t(h)*sw/sh; }
    if (!dw) dw=1; if (!dh) dh=1;
    x=(w-dw)/2; y=(h-dh)/2;
    lv_canvas_fill_bg(o,lv_color_hex(0x080D15),LV_OPA_COVER);
    return true;
  }
  void put(uint16_t dx,uint16_t dy,uint16_t rgb) {
#if LVGL_VERSION_MAJOR < 9 && LV_COLOR_16_SWAP
    rgb=(rgb<<8)|(rgb>>8);
#endif
    pixels[size_t(y+dy)*stride+x+dx]=rgb;
  }
  void finish() {
#if LVGL_VERSION_MAJOR >= 9
    lv_draw_buf_flush_cache(lv_canvas_get_draw_buf(obj), nullptr);
#endif
    lv_obj_invalidate(obj);
  }
};
inline uint16_t rgb565(byte r, byte g, byte b) { return ((r&0xF8u)<<8)|((g&0xFCu)<<3)|(b>>3); }
inline uint16_t le16(const byte *p) {return uint16_t(p[0])|(uint16_t(p[1])<<8);}
inline uint32_t le32(const byte *p) {return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline void put16(byte *p,uint16_t v){p[0]=v;p[1]=v>>8;}
inline void put32(byte *p,uint32_t v){put16(p,v);put16(p+2,v>>16);}
struct JpegContext { fs::File *file; Target target; };
inline size_t jpegInput(JDEC *jd,uint8_t *buf,size_t n) {
  auto &f=*static_cast<JpegContext*>(jd->device)->file;
  if (buf) return f.read(buf,n);
  const size_t pos=f.position();
  if (pos>f.size() || n>f.size()-pos) return 0;
  return f.seek(pos+n)?n:0;
}
inline int jpegOutput(JDEC *jd,void *bitmap,JRECT *rect) {
  auto &t=static_cast<JpegContext*>(jd->device)->target;
  const uint16_t *p=static_cast<const uint16_t*>(bitmap);
  const uint16_t pitch=rect->right-rect->left+1;
  const uint16_t x0=(uint32_t(rect->left)*t.dw+t.sw-1)/t.sw;
  const uint16_t x1=(uint32_t(rect->right+1)*t.dw+t.sw-1)/t.sw;
  const uint16_t y0=(uint32_t(rect->top)*t.dh+t.sh-1)/t.sh;
  const uint16_t y1=(uint32_t(rect->bottom+1)*t.dh+t.sh-1)/t.sh;
  for(uint16_t y=y0;y<y1 && y<t.dh;++y) {
    const uint16_t sy=uint32_t(y)*t.sh/t.dh-rect->top;
    for(uint16_t x=x0;x<x1 && x<t.dw;++x) {
      const uint16_t sx=uint32_t(x)*t.sw/t.dw-rect->left;
      t.put(x,y,p[size_t(sy)*pitch+sx]);
    }
  }
  return 1;
}
inline bool jpeg(fs::File &file,lv_obj_t *obj) {
  void *work=heap_caps_malloc(FOS_PHOTO_JPEG_WORK,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(!work) return false;
  JDEC jd={}; JpegContext ctx={&file,{}};
  bool ok=false;
  if(fos_jd_prepare(&jd,jpegInput,work,FOS_PHOTO_JPEG_WORK,&ctx)==JDR_OK && jd.width && jd.height && jd.width<=FOS_PHOTO_MAX_DIM && jd.height<=FOS_PHOTO_MAX_DIM) {
    // The LVGL fork has no complete reduced-IDCT implementation. Stream
    // full MCUs and sample directly into the fitted destination instead.
    if(ctx.target.init(obj,jd.width,jd.height)) {
      ok=fos_jd_decomp(&jd,jpegOutput,0)==JDR_OK;
      ctx.target.finish();
    }
  }
  heap_caps_free(work); return ok;
}
inline bool bmp(fs::File &file,lv_obj_t *obj) {
  byte hdr[54];
  if(file.read(hdr,sizeof(hdr))!=sizeof(hdr) || hdr[0]!='B' || hdr[1]!='M' || le32(hdr+14)<40 || le16(hdr+26)!=1 || le32(hdr+30)!=0) return false;
  const int32_t w=le32(hdr+18), signedH=le32(hdr+22);
  const uint16_t bits=le16(hdr+28);
  if(w<=0 || w>int32_t(FOS_PHOTO_MAX_DIM) || !signedH || signedH < -int32_t(FOS_PHOTO_MAX_DIM) || signedH>int32_t(FOS_PHOTO_MAX_DIM) || (bits!=24 && bits!=32)) return false;
  const uint16_t h=signedH<0?-signedH:signedH;
  const uint32_t offset=le32(hdr+10), pitch=(uint32_t(w)*(bits/8)+3)&~3u;
  if(offset<54 || uint64_t(offset)+uint64_t(pitch)*h>file.size()) return false;
  Target t={}; if(!t.init(obj,w,h)) return false;
  byte *row=static_cast<byte*>(heap_caps_malloc(pitch,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!row) return false;
  bool ok=true; uint16_t last=0xFFFF;
  for(uint16_t y=0;y<t.dh;++y) {
    const uint16_t sy=uint32_t(y)*h/t.dh;
    if(last!=sy) { if(!file.seek(offset+pitch*(signedH<0?sy:h-1-sy)) || file.read(row,pitch)!=pitch) {ok=false;break;} last=sy; }
    for(uint16_t x=0;x<t.dw;++x) {const byte *p=row+(uint32_t(x)*w/t.dw)*(bits/8);t.put(x,y,rgb565(p[2],p[1],p[0]));}
  }
  heap_caps_free(row); t.finish(); return ok;
}
inline bool load(fs::FS &fs,const char *path,lv_obj_t *obj) {
  lv_obj_update_layout(obj);
  lv_canvas_fill_bg(obj,lv_color_hex(0x080D15),LV_OPA_COVER);
  fs::File file=fs.open(path,FILE_READ);
  if(!file || file.isDirectory()) return false;
  byte sig[2]; if(file.read(sig,2)!=2 || !file.seek(0)) return false;
  const bool ok=sig[0]==0xFF && sig[1]==0xD8?jpeg(file,obj):sig[0]=='B' && sig[1]=='M'?bmp(file,obj):false;
  file.close();
  if(!ok) lv_canvas_fill_bg(obj,lv_color_hex(0x080D15),LV_OPA_COVER);
  return ok;
}
}
