#include "FosUsbKeyboard.h"
#include "FosKeyboardLayout.h"
#include <Arduino.h>
#include <Preferences.h>
#include <usb/usb_host.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <atomic>
#include <cstring>

// Boot HID output bits and usage codes (compile-time constants).
#define KB_LED_NUM 0x01
#define KB_LED_CAPS 0x02
#define KB_LED_SCROLL 0x04
#define KB_LED_MASK 0x07
#define KB_LED_UNSENT 0xff
#define KB_ACTION_HOME 0x08
#define KB_MOD_SUPER 0x88
#define KB_KEY_CAPS 0x39
#define KB_KEY_SCROLL 0x47
#define KB_KEY_NUM 0x53
#define KB_REPORT_QUEUE_LENGTH 24
#define KB_REPEAT_DELAY_MS 450U
#define KB_REPEAT_PERIOD_MS 45U
#define KB_CONTROL_SETUP_SIZE 8
#define KB_LED_TRANSFER_SIZE 9

namespace {
using namespace fos_keyboard;
Preferences prefs;
bool prefsReady, desired, reserved, started, rootPowered;
Layout layout = German;
std::atomic<bool> acceptReports{false};
std::atomic<uint32_t> reportEpoch{0};
// One shared byte is the lock state for both text mapping and physical LEDs.
// UI task writes; USB client task reads. Num Lock starts on as before.
std::atomic<byte> lockLeds{KB_LED_NUM};
struct Packet { Report report; uint32_t epoch; };
QueueHandle_t reports;
usb_host_client_handle_t client;
usb_device_handle_t device;
Interface iface{};
usb_transfer_t *control, *input;
bool claimed, gone, failed, controlBusy, inputBusy, protocolReady;
byte pendingAddress, heldActions;
byte lastLedAttempt = KB_LED_UNSENT;

// Only the USB client task touches USB transfer/device handles. LVGL is never
// called from either USB task. No raw keystrokes or passwords go to Serial.
void invalidateReports() { reportEpoch.fetch_add(1); }
void reportCallback(usb_transfer_t *t) {
  inputBusy = false;
  if (gone || failed) return;
  if (t->status != USB_TRANSFER_STATUS_COMPLETED) { failed = true; invalidateReports(); return; }
  if (t->actual_num_bytes == sizeof(Report)) {
    Packet p{}; memcpy(&p.report, t->data_buffer, sizeof(Report));
    // Track physical edges before focus/queue gating. A held Super or Lock key
    // must not fire again just because focus, layout or the screen changed.
    byte actions = 0;
    if (valid(p.report)) {
      if (contains(p.report, KB_KEY_NUM)) actions |= KB_LED_NUM;
      if (contains(p.report, KB_KEY_CAPS)) actions |= KB_LED_CAPS;
      if (contains(p.report, KB_KEY_SCROLL)) actions |= KB_LED_SCROLL;
      if (p.report.mods & KB_MOD_SUPER) actions |= KB_ACTION_HOME;
      p.report.reserved = actions & ~heldActions;
      heldActions = actions;
    } else p.report.reserved = 0;
    // The reserved byte of the internal queued report carries only edge flags;
    // no extra per-packet memory is needed. Never trust the wire reserved byte.
    if (!acceptReports.load()) return;
    p.epoch = reportEpoch.load();
    if (xQueueSend(reports, &p, 0) != pdTRUE) {
      // Drop the backlog on overload; never leave an autorepeat key stuck.
      invalidateReports(); xQueueReset(reports);
      p.epoch = reportEpoch.load(); xQueueSend(reports, &p, 0);
    }
  }
}
void protocolCallback(usb_transfer_t *t) {
  controlBusy = false;
  if (gone) return;
  if (t->status != USB_TRANSFER_STATUS_COMPLETED) { failed = true; return; }
  protocolReady = true;
  Serial.println("[USB-KB] Boot-protocol keyboard ready.");
}
void ledCallback(usb_transfer_t *t) {
  controlBusy = false;
  if (!gone && t->status != USB_TRANSFER_STATUS_COMPLETED)
    Serial.println("[USB-KB] LED output report rejected; keyboard input remains active.");
}
void syncLeds() {
  if (!device || !protocolReady || gone || failed || controlBusy) return;
  const byte wanted = lockLeds.load();
  if (lastLedAttempt == wanted) return;
  // HID SET_REPORT(Output, report ID 0), interface recipient, one byte payload.
  // Reuse the existing EP0 transfer after SET_PROTOCOL has completed.
  const byte request[KB_LED_TRANSFER_SIZE] = {0x21,0x09,0,0x02,iface.number,0,1,0,wanted};
  memcpy(control->data_buffer, request, sizeof(request));
  control->num_bytes = sizeof(request);
  control->callback = ledCallback;
  lastLedAttempt = wanted; // no tight retry loop on keyboards rejecting LEDs
  controlBusy = usb_host_transfer_submit_control(client, control) == ESP_OK;
  if (!controlBusy) Serial.println("[USB-KB] LED output submission failed; keyboard input remains active.");
}
void eventCallback(const usb_host_client_event_msg_t *e, void *) {
  if (e->event == USB_HOST_CLIENT_EVENT_NEW_DEV && !device) pendingAddress = e->new_dev.address;
  if (e->event == USB_HOST_CLIENT_EVENT_DEV_GONE && device == e->dev_gone.dev_hdl) {
    gone = true; invalidateReports();
  }
}
void closeDevice() {
  if (!device || inputBusy || controlBusy) return;
  if (claimed && usb_host_interface_release(client, device, iface.number) != ESP_OK) return;
  claimed = false;
  if (usb_host_device_close(client, device) != ESP_OK) return;
  usb_host_transfer_free(input); usb_host_transfer_free(control);
  input = control = nullptr; device = nullptr;
  gone = failed = protocolReady = false;
  heldActions = 0; lastLedAttempt = KB_LED_UNSENT;
  invalidateReports();
  Serial.println("[USB-KB] Keyboard released.");
}
void openDevice(byte address) {
  heldActions = 0; lastLedAttempt = KB_LED_UNSENT;
  if (usb_host_device_open(client, address, &device) != ESP_OK) { device = nullptr; return; }
  const usb_config_desc_t *config = nullptr;
  if (usb_host_get_active_config_descriptor(device, &config) != ESP_OK || !config ||
      !findBootKeyboard(reinterpret_cast<const uint8_t *>(config), config->wTotalLength, iface)) {
    Serial.println("[USB-KB] USB device has no boot keyboard interface."); failed = true; return;
  }
  if (usb_host_interface_claim(client, device, iface.number, 0) != ESP_OK) { failed = true; return; }
  claimed = true;
  if (usb_host_transfer_alloc(KB_LED_TRANSFER_SIZE, 0, &control) != ESP_OK ||
      usb_host_transfer_alloc(iface.packet, 0, &input) != ESP_OK) { failed = true; return; }
  // HID SET_PROTOCOL(BOOT), host-to-interface, zero data stage.
  const byte request[KB_CONTROL_SETUP_SIZE] = {0x21,0x0b,0,0,iface.number,0,0,0};
  memcpy(control->data_buffer, request, sizeof(request));
  control->device_handle = device; control->bEndpointAddress = 0;
  control->num_bytes = sizeof(request); control->callback = protocolCallback;
  input->device_handle = device; input->bEndpointAddress = iface.endpoint;
  input->num_bytes = iface.packet; input->callback = reportCallback;
  controlBusy = usb_host_transfer_submit_control(client, control) == ESP_OK;
  if (!controlBusy) failed = true;
  invalidateReports();
}
void daemonTask(void *) {
  for (;;) { uint32_t flags = 0; usb_host_lib_handle_events(portMAX_DELAY, &flags); }
}
void clientTask(void *) {
  usb_host_client_config_t config{}; config.max_num_event_msg = 8;
  config.async.client_event_callback = eventCallback;
  if (usb_host_client_register(&config, &client) != ESP_OK) {
    Serial.println("[USB-KB] Cannot register client; restart required."); vTaskDelete(nullptr); return;
  }
  byte addresses[8]; int count = 0;
  if (usb_host_device_addr_list_fill(8, addresses, &count) == ESP_OK && count) pendingAddress = addresses[0];
  for (;;) {
    usb_host_client_handle_events(client, pdMS_TO_TICKS(10));
    if (device && (gone || failed)) {
      if (inputBusy && claimed) { usb_host_endpoint_halt(device, iface.endpoint); usb_host_endpoint_flush(device, iface.endpoint); }
      closeDevice();
    }
    if (!device && pendingAddress) { const byte address = pendingAddress; pendingAddress = 0; openDevice(address); }
    syncLeds();
    if (device && protocolReady && !gone && !failed && !inputBusy) {
      inputBusy = usb_host_transfer_submit(input) == ESP_OK;
      if (!inputBusy) { failed = true; invalidateReports(); }
    }
  }
}

lv_obj_t *target, *targetKeyboard;
Report previous{};
uint32_t seenEpoch, repeatAt;
byte repeatKey;
void resetKeys() { previous = {}; repeatKey = 0; }
void targetDeleted(lv_event_t *e) {
  auto *obj = static_cast<lv_obj_t *>(lv_event_get_target(e));
  if (obj == target) target = nullptr;
  if (obj == targetKeyboard) targetKeyboard = nullptr;
  resetKeys(); invalidateReports();
}
void clearFocus() {
  if (target && lv_obj_is_valid(target)) lv_obj_remove_event_cb(target, targetDeleted);
  if (targetKeyboard && lv_obj_is_valid(targetKeyboard)) lv_obj_remove_event_cb(targetKeyboard, targetDeleted);
  target = targetKeyboard = nullptr; resetKeys(); invalidateReports();
}
void pointerPressed(lv_event_t *e) {
  auto *obj = static_cast<lv_obj_t *>(lv_event_get_param(e));
  for (; obj; obj = lv_obj_get_parent(obj)) {
    if (lv_obj_check_type(obj, &lv_textarea_class)) { fos_usb_keyboard_focus(obj); return; }
    if (lv_obj_check_type(obj, &lv_keyboard_class)) { fos_usb_keyboard_focus(lv_keyboard_get_textarea(obj), obj); return; }
  }
  clearFocus();
}
bool targetUsable() {
  if (!target || !lv_obj_is_valid(target) || lv_obj_has_state(target, LV_STATE_DISABLED) ||
      lv_obj_get_screen(target) != lv_screen_active()) return false;
  if (lv_obj_is_visible(target)) return true;
  // Storage Manager uses a deliberately hidden, 1x1 textarea behind its visible keyboard.
  return targetKeyboard && lv_obj_is_valid(targetKeyboard) && lv_obj_is_visible(targetKeyboard) &&
      lv_keyboard_get_textarea(targetKeyboard) == target;
}
bool dispatch(byte key, byte mods) {
  if (!targetUsable()) return false;
  if (mods & (KB_MOD_SUPER | 0x04) || ((mods & 0x11) && !(mods & 0x40))) return false;
  auto *ta = target;
  uint32_t special = 0;
  const byte leds = lockLeds.load();
  if (!(leds & KB_LED_NUM) && key >= 0x59 && key <= 0x63) {
    static const byte nav[] = {0x4d,0x51,0,0x50,0,0x4f,0x4a,0x52,0,0,0x4c}; key = nav[key-0x59];
  }
  switch(key) {
    case 0x28: case 0x58:
      if (targetKeyboard && !lv_obj_is_visible(ta)) { lv_obj_send_event(targetKeyboard, LV_EVENT_READY, nullptr); return false; }
      if (lv_textarea_get_one_line(ta)) { lv_obj_send_event(ta, LV_EVENT_READY, nullptr); return false; }
      lv_textarea_add_text(ta,"\n"); return true;
    case 0x29:
      if (targetKeyboard && lv_obj_is_valid(targetKeyboard)) lv_obj_send_event(targetKeyboard, LV_EVENT_CANCEL, nullptr);
      clearFocus(); return false;
    case 0x2a: special=LV_KEY_BACKSPACE; break;
    case 0x4c: special=LV_KEY_DEL; break;
    case 0x4a: special=LV_KEY_HOME; break;
    case 0x4d: special=LV_KEY_END; break;
    case 0x4f: special=LV_KEY_RIGHT; break;
    case 0x50: special=LV_KEY_LEFT; break;
    case 0x51: special=LV_KEY_DOWN; break;
    case 0x52: special=LV_KEY_UP; break;
    case 0x2b: return false; // no focus traversal or literal tabs in passwords
  }
  if (special) { lv_obj_send_event(ta, LV_EVENT_KEY, &special); return true; }
  const uint16_t ch = character(layout,key,mods,leds & KB_LED_CAPS,leds & KB_LED_NUM);
  if (ch) {
    char utf8[4] = {};
    if (ch < 0x80) utf8[0] = char(ch);
    else if (ch < 0x800) { utf8[0]=char(0xc0|(ch>>6)); utf8[1]=char(0x80|(ch&0x3f)); }
    else { utf8[0]=char(0xe0|(ch>>12)); utf8[1]=char(0x80|((ch>>6)&0x3f)); utf8[2]=char(0x80|(ch&0x3f)); }
    lv_textarea_add_text(ta, utf8); return true;
  }
  return false;
}
}

void fos_usb_keyboard_begin() {
  prefsReady = prefs.begin("fos_keyboard", false);
  if (prefsReady) {
    desired = prefs.getBool("enabled", false);
    const byte saved = prefs.getUChar("layout", German); if (saved < Count) layout = static_cast<Layout>(saved);
  }
  for (lv_indev_t *i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i))
    if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER) lv_indev_add_event_cb(i, pointerPressed, LV_EVENT_PRESSED, nullptr);
}
bool fos_usb_keyboard_enabled() { return desired; }
bool fos_usb_keyboard_set_enabled(bool value) {
  if (value != desired && (!prefsReady || prefs.putBool("enabled", value) != 1)) return false;
  desired = value;
  if (!value) { acceptReports.store(false); invalidateReports(); resetKeys(); }
  return true;
}
byte fos_usb_keyboard_layout() { return layout; }
bool fos_usb_keyboard_set_layout(byte value) {
  if (value >= Count) return false;
  if (value != layout && (!prefsReady || prefs.putUChar("layout", value) != 1)) return false;
  layout = static_cast<Layout>(value); resetKeys(); invalidateReports(); return true;
}
bool fos_usb_keyboard_host_reserved() { return reserved; }
bool fos_usb_keyboard_start() {
  if (started) return true;
  if (reserved) return false;
  reports = xQueueCreate(KB_REPORT_QUEUE_LENGTH, sizeof(Packet)); if (!reports) return false;
  usb_host_config_t config{}; // P4 default peripheral is native HS (Type-A).
  config.root_port_unpowered = true;
#if CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK
  config.enum_filter_cb = [](const usb_device_desc_t *, uint8_t *) { return true; };
#endif
  esp_err_t result = usb_host_install(&config);
  if (result != ESP_OK) { vQueueDelete(reports); reports = nullptr; Serial.printf("[USB-KB] Host install failed: %s\n", esp_err_to_name(result)); return false; }
  reserved = true;
  if (xTaskCreate(daemonTask,"fos_usb_host",4096,nullptr,5,nullptr) != pdPASS ||
      xTaskCreate(clientTask,"fos_usb_hid",4096,nullptr,4,nullptr) != pdPASS) {
    Serial.println("[USB-KB] USB task allocation failed; restart required."); return false;
  }
  started = true;
  Serial.println("[USB-KB] Native USB-A host started; waiting for a boot keyboard.");
  return true;
}
void fos_usb_keyboard_focus(lv_obj_t *ta, lv_obj_t *kb) {
  if (target == ta && targetKeyboard == kb) return;
  clearFocus();
  if (!ta || !lv_obj_is_valid(ta) || !lv_obj_check_type(ta, &lv_textarea_class)) return;
  target = ta; targetKeyboard = kb;
  lv_obj_add_event_cb(target,targetDeleted,LV_EVENT_DELETE,nullptr);
  if (kb) lv_obj_add_event_cb(kb,targetDeleted,LV_EVENT_DELETE,nullptr);
}
bool fos_usb_keyboard_poll(bool allowInput) {
  if (!started) return false;
  if (rootPowered != desired) {
    const esp_err_t result = usb_host_lib_set_root_port_power(desired);
    if (result == ESP_OK) rootPowered = desired;
    else {
      // Do not repeatedly log or retry on every UI frame. Input still gates off.
      rootPowered = desired;
      Serial.printf("[USB-KB] Root port power change: %s\n", esp_err_to_name(result));
    }
  }
  const bool allowed = desired && allowInput;
  if (acceptReports.exchange(allowed) != allowed) invalidateReports();
  const uint32_t epoch = reportEpoch.load();
  if (seenEpoch != epoch) { seenEpoch = epoch; resetKeys(); }
  if (!allowed) { xQueueReset(reports); resetKeys(); return false; }
  Packet packet{};
  for (byte n=0; n<KB_REPORT_QUEUE_LENGTH && xQueueReceive(reports,&packet,0)==pdTRUE; ++n) {
    if (packet.epoch != reportEpoch.load()) continue;
    if (seenEpoch != packet.epoch) { seenEpoch = packet.epoch; resetKeys(); }
    const Report &r = packet.report;
    if (!valid(r)) { resetKeys(); continue; }
    if (r.reserved & KB_LED_MASK)
      lockLeds.store(lockLeds.load() ^ (r.reserved & KB_LED_MASK));
    if (r.reserved & KB_ACTION_HOME) {
      clearFocus(); xQueueReset(reports);
      return true; // the sketch handles navigation on the LVGL/Arduino task
    }
    if (!contains(r,repeatKey)) repeatKey=0;
    for (byte key : r.keys) {
      if (!key || contains(previous,key)) continue;
      if (key == KB_KEY_CAPS || key == KB_KEY_NUM || key == KB_KEY_SCROLL) continue;
      if (dispatch(key,r.mods)) { repeatKey=key; repeatAt=millis()+KB_REPEAT_DELAY_MS; }
      if (reportEpoch.load()!=packet.epoch) break;
    }
    if (reportEpoch.load()==packet.epoch) previous=r; else resetKeys();
  }
  if (!targetUsable()) repeatKey=0;
  if (repeatKey && seenEpoch == reportEpoch.load() && int32_t(millis()-repeatAt)>=0) {
    if (!dispatch(repeatKey,previous.mods)) repeatKey=0;
    repeatAt=millis()+KB_REPEAT_PERIOD_MS;
  }
  return false;
}
