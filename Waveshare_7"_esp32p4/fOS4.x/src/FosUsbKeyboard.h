#pragma once
#include <Arduino.h>
#include <lvgl.h>
void fos_usb_keyboard_begin();
bool fos_usb_keyboard_enabled();
bool fos_usb_keyboard_set_enabled(bool enabled);
byte fos_usb_keyboard_layout();
bool fos_usb_keyboard_set_layout(byte layout);
bool fos_usb_keyboard_start(); // only when the HS controller is available
bool fos_usb_keyboard_host_reserved(); // until reset, even if input disabled
bool fos_usb_keyboard_poll(bool allowInput); // true once per Super press: navigate Home
void fos_usb_keyboard_focus(lv_obj_t *textarea, lv_obj_t *keyboard = nullptr);
