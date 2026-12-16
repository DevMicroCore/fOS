#pragma once
#include <FS.h>
#include <lvgl.h>
bool fosCameraOpen();
int8_t fosCameraPreview(lv_obj_t *canvas);
bool fosCameraSave(fs::FS &fs,const char *path);
void fosCameraClose();
