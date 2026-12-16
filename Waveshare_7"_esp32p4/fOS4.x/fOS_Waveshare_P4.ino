#include "src/fapp/FAppLayoutUnits.h"
#include <lvgl.h>
#include "FosBoard.h"
#include "src/FosRtc.h"
#include "src/FosUsbStorage.h"
#include "src/FosUsbKeyboard.h"
#include "ui.h"
#include "esp_system.h"
#include <esp_chip_info.h>
#include "Arduino.h"
#include <memory>
#include <new>
// LVGL + SD manifests + fScript UI require more than Arduino's default 8-KB loopTask stack.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);
#include "FosStorage.h"
#include <SPI.h>
#include "Audio.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "ui_Email.h"
#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include <esp_sleep.h>
#include <time.h>
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ota_recovery_manager.h"
#include "SecureCredentials.h"
#include "src/core/FOSVersion.h"
#include "src/fapp/FAppLoader.h"
#include "src/fapp/FAppUiRegistry.h"
#include "src/fapp/FAppRuntime.h"
#include "src/fapp/FAppEventBridge.h"
#include "src/fapp/LvglFAppUiApi.h"
#include "src/fapp/FAppManifest.h"
#include "src/fapp/FAppHttpApi.h"
#include "AppStoreRuntime.h"
#if !defined(CONFIG_IDF_TARGET_ESP32P4)
#error "Select ESP32P4 Dev Module for this fOS port."
#endif
#ifndef BOARD_HAS_PSRAM
#error "Enable PSRAM for fOS on Waveshare P4."
#endif

void setup();
void loop();
static int getUiFieldPixels(const String& line, const char* key, int parent, int fallback);
void audioEvent(Audio::msg_t info);
static bool canGiveSdToUsb();
static void handleRtcBackupButton();
static void prepareSdForUsb();
static void returnedSdFromUsb(bool mounted);
static void disableUsbStorage(lv_event_t *event);
static void showUsbStorageStatus();
static void syncUsbKeyboardUi();
static void usbKeyboardGoHome();
static void usbKeyboardSwitchEvent(lv_event_t *e);
static void usbKeyboardLayoutEvent(lv_event_t *e);
static void usbStorageSwitchEvent(lv_event_t *e);
static void usbModeNotice(const char *message);
static bool gUsbKeyboardStartAttempted = false;

#define WIFI_DIR  "/system/wifi"
#define WIFI_FILE "/system/wifi/wlans.txt"
#define WIFI_FILE_TEMP "/system/wifi/wlans.tmp"
#define WIFI_FILE_BACKUP "/system/wifi/wlans.bak"
#define WIFI_ENABLED_FILE "/system/wifi/enabled.txt"
#define TIMEZONE_DIR  "/system/timezone"
#define TIMEZONE_FILE "/system/timezone/timezone.txt"
#define DISPLAY_DIR "/system/display"
#define DISPLAY_FILE "/system/display/brightness.txt"
#define UPDATE_DIR "/system/update"
#define TEXT_DIR "/text"
#define MUSIC_FILES_DIR   "/music/files"
#define WEBRADIO_DIR "/music/webradio"
#define WEBRADIO_FILE "/music/webradio/webradio.txt"
#define APPS_DIR "/apps"
#define EMAIL_DIR "/email"
#define EMAIL_INBOX_DIR "/email/inbox"
#define EMAIL_OUTGOING_DIR "/email/outgoing"
#define EMAIL_SYSTEM_DIR "/system/email"
#define EMAIL_LOGIN_FILE "/system/email/login.txt"
#define EMAIL_LOGIN_TEMP "/system/email/login.tmp"
#define EMAIL_LOGIN_BACKUP "/system/email/login.bak"

#define MAX_LAUNCHER_APPS 7
#define MAX_INSTALLED_APPS 40
#define MAX_EMAIL_MESSAGES 30
#define EMAIL_MAX_BODY_CHARS 2200
#define EMAIL_MAX_RAW_CHARS 24000
#define EMAIL_MAX_FETCH_PER_RUN 10
#define MAX_WIFI_PROFILES 5
#define MAX_SCANNED_NETWORKS 20
#define LVGL_DRAW_BUFFER_PIXELS (1024U * 40U)
#define DEFAULT_TIME_ZONE_INDEX 0U
#define MIN_BRIGHTNESS_PERCENT 5U
#define DEFAULT_BRIGHTNESS_PERCENT 100U
#define SLEEP_BUTTON_GPIO GPIO_NUM_52
#define USE_REAL_MCU_SLEEP false
#define SLEEP_BUTTON_DEBOUNCE_MS 80UL
#define SLEEP_BUTTON_RELEASE_TIMEOUT_MS 1500UL
#define SLEEP_BUTTON_LONG_PRESS_MS 1500UL
#define SLEEP_BUTTON_LONG_PRESS_RELEASE_TIMEOUT_MS 10000UL
#define WIFI_RECONNECT_INTERVAL_MS 30000UL


extern "C" void deleteSelectedFile(void);

/* ================= DISPLAY ================= */
// Display and touch are provided by the Waveshare board adapter.

/* ================= AUDIO ================= */
Audio audio;
static bool gAudioReady = false;

struct LauncherAppEntry {
  String folderName;
  String iconText;
  String displayName;
};

static LauncherAppEntry gLauncherApps[MAX_INSTALLED_APPS];
static FAppLoader gFAppLoader;
static FAppUiRegistry gFAppUiRegistry;
static FAppKeyboardController gFAppKeyboards;
static LvglFAppUiApi gFAppUiApi(gFAppUiRegistry, &gFAppKeyboards);
static FAppRuntime gFAppRuntime;
static FAppEventBridge gFAppEventBridge;
static FAppHttpApi gFAppHttpApi;
// Click callbacks only queue launches. The heavy SD/LVGL initialization runs in loop(),
// after lv_timer_handler() unwinds, to avoid deep nested stack frames.
static int16_t gPendingAppOpen = -1;
static bool gFAppErrorShown = false;
static unsigned long gFAppLastTimerMs = 0;
static uint32_t gFAppTimerIntervalMs = 60000UL;
static bool gFAppRestartPending = false;
static bool gFAppAudioPlaying = false;
static bool gFAppAudioIsLocalFile = false;
static uint8_t gLauncherAppCount = 0;
static uint8_t gLauncherAppIndices[MAX_LAUNCHER_APPS];
static String gStorageManagerCurrentDir = "/";
static String gStorageManagerNewFolderDraft = "";
static int8_t gCurrentAppIndex = -1;

struct EmailLoginConfig {
  String protocol;
  String email;
  String user;
  String password;
  String pop3Server;
  String imapServer;
  String smtpServer;
  String fromEmail;
  String replyTo;
  String senderName;
  String imapFolder;
  uint16_t pop3Port;
  uint16_t imapPort;
  uint16_t smtpPort;
  bool pop3Ssl;
  bool imapSsl;
  bool smtpSsl;
  bool smtpStartTls;
  bool allowTechnicalSender;
};

struct EmailMessageEntry {
  String uid;
  String filePath;
  String from;
  String to;
  String subject;
  String date;
  String status;
  String body;
};

static EmailMessageEntry gEmailMessages[MAX_EMAIL_MESSAGES];
static uint8_t gEmailMessageCount = 0;
static EmailMessageEntry gOutgoingEmailMessages[MAX_EMAIL_MESSAGES];
static uint8_t gOutgoingEmailMessageCount = 0;
static bool gEmailFetchRunning = false;
static bool gEmailUiVisible = false;
static unsigned long gEmailLastSendEventMs = 0;

/* ================= LVGL ================= */
static uint32_t last_tick = 0;
static lv_display_t *gDisplay = nullptr;
static uint16_t *buf1 = nullptr;

/* ================= SD ================= */
// microSD uses the Waveshare SDMMC bus; pins are in src/FosBoard.cpp.

bool sd_ok = false;
uint64_t totalBytes = 0;
uint64_t usedBytes  = 0;
uint64_t freeBytes  = 0;
uint8_t usedPercent = 0;

/* ================= Wifi ================= */
struct WifiProfile {
  String ssid;
  String pass;
};

struct ScannedNetwork {
  String ssid;
  int8_t rssi;
};

struct TimeZoneEntry {
  const char* label;
  const char* tzRule;
};

static const TimeZoneEntry kTimeZones[] = {
  { "Europe/Berlin (CET/CEST)", "CET-1CEST,M3.5.0,M10.5.0/3" },
  { "UTC (GMT+0)", "UTC0" },
  { "Europe/London (GMT/BST)", "GMT0BST,M3.5.0/1,M10.5.0" },
  { "America/New_York (EST/EDT)", "EST5EDT,M3.2.0/2,M11.1.0/2" },
  { "America/Chicago (CST/CDT)", "CST6CDT,M3.2.0/2,M11.1.0/2" },
  { "America/Denver (MST/MDT)", "MST7MDT,M3.2.0/2,M11.1.0/2" },
  { "America/Los_Angeles (PST/PDT)", "PST8PDT,M3.2.0/2,M11.1.0/2" },
  { "Europe/Helsinki (EET/EEST)", "EET-2EEST,M3.5.0/3,M10.5.0/4" },
  { "Asia/Tokyo (JST)", "JST-9" },
  { "Asia/Seoul (KST)", "KST-9" },
  { "Asia/Shanghai (CST)", "CST-8" },
  { "Asia/Kolkata (IST)", "IST-5:30" },
  { "Australia/Sydney (AEST/AEDT)", "AEST-10AEDT,M10.1.0,M4.1.0/3" },
  { "Pacific/Auckland (NZST/NZDT)", "NZST-12NZDT,M9.5.0/2,M4.1.0/3" }
};

static uint8_t currentTimeZoneIndex = DEFAULT_TIME_ZONE_INDEX;
static unsigned long lastNtpSyncAttempt = 0;
static unsigned long lastClockUiUpdate = 0;
static uint8_t gBrightnessPercent = DEFAULT_BRIGHTNESS_PERCENT;
static bool gWifiEnabled = false;
static ScannedNetwork gScannedNetworks[MAX_SCANNED_NETWORKS];
static uint8_t gScannedNetworkCount = 0;
static bool gDisplaySuspended = false;
static bool gSleepAfterBusy = false;
static bool gSleepButtonLastReading = HIGH;
static bool gSleepButtonStableState = HIGH;
static bool gSleepButtonPressLevel = LOW;
static bool gSleepButtonReleaseLevel = HIGH;
static unsigned long gSleepButtonLastChangeMs = 0;

static const char * const kWeekdaysEn[] = {
  "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
};
static const char * const kMonthsEn[] = {
  "Jan", "Feb", "Mar", "Apr", "May", "Jun",
  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

static bool ensureAppsDirectory();
static String pathBasename(const String& path);
static void clearLauncherPage(lv_obj_t * page);
static void clearAppContentArea();
static lv_obj_t * getLauncherSlotByIndex(int index);
void updateSDUIData(void);
static bool parseAppManifestFile(const String& folderPath, LauncherAppEntry * app);
static void loadAppsFromSdCard();
static void drawLauncherApps();
static void showAppContentForIndex(int appIndex);
static void refreshVisibleSdAppForThemeChange();
static void launcherAppTileEvent(lv_event_t * e);
static bool readTextFileLimited(const String& path, String * out, size_t maxLen);
static String decodeEscapedText(const String& text);
static String getUiField(const String& line, const char* key);
static int getUiFieldInt(const String& line, const char* key, int defaultValue);
static uint32_t getUiFieldColor(const String& line, const char* key, uint32_t defaultValue);
static bool getUiFieldBool(const String& line, const char* key, bool defaultValue);

static bool renderAppLayout(const LauncherAppEntry& app, const FAppManifest& manifest);
static void resetFAppKeyboardBindings();
static bool renderAppTextContent(const LauncherAppEntry& app, const FAppManifest& manifest);
static void stopFAppAudio();
static void resetEmailAppState();
static bool ensureEmailDirectories();
static bool loadEmailLoginConfig(EmailLoginConfig * cfg);
static void loadCachedEmails();
static void loadCachedOutgoingEmails();
static void fillEmailRollers();
static bool fetchNewPop3Emails();
static bool fetchNewImapEmails();
static bool fetchNewEmails();
static bool sendSmtpEmail(const String& recipient, const String& subject, const String& body, String * status);
static String emailFormatRfc2822Date();
static void emailSelectEvent(lv_event_t * e);
static void emailTextAreaEvent(lv_event_t * e);
static void emailSendButtonEvent(lv_event_t * e);
static void renderEmailApp();
extern "C" void SendEmail(lv_event_t * e);
static String getStorageManagerParentPath(const String& path);
static String joinStorageManagerPath(const String& base, const String& name);
static bool isProtectedStoragePath(const String& path);
static bool removeStoragePathRecursive(const String& path);
static uint8_t normalizeBrightnessPercent(int value);
static uint8_t brightnessPercentToLevel(int percent);
static void applyDisplayBrightnessPercent(int percent, bool updateSlider);
static bool saveCurrentBrightness();
static void loadSavedBrightness();
static bool saveDisplayThemeIndex(uint8_t themeIdx);
static uint8_t wifiRssiToQualityPercent(int8_t rssi);
static bool saveWifiEnabledState(bool enabled);
static void loadWifiEnabledState();
static void applyWifiBootUiState();
static void updateWifiSelectorDropdown();
static void setupSleepButton();
static bool hasUninterruptibleProcess();
static void setDisplayPower(bool enabled);
static gpio_int_type_t getSleepButtonWakeInterrupt();
static bool waitForSleepButtonRelease(unsigned long timeoutMs);
static bool waitForSleepButtonLongPress(unsigned long holdMs);
static void enterButtonSleep(bool forceMcuSleep);
static void handleSleepButton();

// Explicit prototypes for functions using custom types.
// Arduino CLI may otherwise insert generated prototypes before the declarations
// of EmailLoginConfig, EmailMessageEntry, WifiProfile or fScript types.
// Keep these here (after the structs and headers), including the static linkage.
static bool fappControlAudio(FAppNativeFunction function, const FAppValue * arguments, uint8_t, FAppValue * result);
static void applyEmailLoginKeyValue(EmailLoginConfig * cfg, String key, String value);
static bool parseCachedEmailFile(const String& path, EmailMessageEntry * msg);
static uint64_t emailNumericFallbackKey(const EmailMessageEntry& msg);
static bool emailMessageIsNewer(const EmailMessageEntry& left, const EmailMessageEntry& right);
static void sortEmailMessagesNewestFirst(EmailMessageEntry * messages, uint8_t count);
static void loadEmailMessagesFromDir(const char * directoryPath, EmailMessageEntry * messages, uint8_t * count);
static void fillEmailRoller(lv_obj_t * roller, EmailMessageEntry * messages, uint8_t messageCount, const char * emptyText, bool outgoing);
static void emailApplyHeaderLine(EmailMessageEntry * msg, const String& headerLine);
static EmailMessageEntry emailParseRawMessage(const String& uid, const String& raw);
static bool saveEmailToInbox(const EmailMessageEntry& msg);
static bool imapReadGreeting(WiFiClientSecure& client);
static int imapFetchRecentUidList(WiFiClientSecure& client, int * tagCounter, int existsCount, String * uids, int maxUids);
static bool imapFetchRawMessage(WiFiClientSecure& client, int * tagCounter, const String& uid, String * raw);
static void smtpPrintDotStuffedText(WiFiClientSecure& client, const String& content);
int loadWifiProfiles(WifiProfile profiles[]);

uint8_t getTimeZoneCount()
{
  return sizeof(kTimeZones) / sizeof(kTimeZones[0]);
}

uint8_t normalizeTimeZoneIndex(int index)
{
  if (index < 0 || index >= getTimeZoneCount()) {
    return DEFAULT_TIME_ZONE_INDEX;
  }
  return index;
}

int8_t findTimeZoneIndex(const String& value)
{
  for (uint8_t i = 0; i < getTimeZoneCount(); i++) {
    if (value == kTimeZones[i].tzRule || value == kTimeZones[i].label) {
      return static_cast<int8_t>(i);
    }
  }
  return -1;
}

bool isSystemTimeValid()
{
  return time(nullptr) > 1609459200;  // 2021-01-01
}

void requestNtpSync(bool force)
{
  if (WiFi.status() != WL_CONNECTED) return;
  if (!force && isSystemTimeValid()) return;

  if (!force && millis() - lastNtpSyncAttempt < 30000) return;
  lastNtpSyncAttempt = millis();

  configTzTime(
    kTimeZones[currentTimeZoneIndex].tzRule,
    "pool.ntp.org",
    "time.nist.gov",
    "time.google.com"
  );
}

void applyTimeZone(int index, bool syncNtp)
{
  currentTimeZoneIndex = normalizeTimeZoneIndex(index);

  setenv("TZ", kTimeZones[currentTimeZoneIndex].tzRule, 1);
  tzset();

  if (syncNtp) {
    requestNtpSync(true);
  }
}

bool saveCurrentTimeZone()
{
  if (!sd_ok) return false;

  if (!SD_MMC.exists(TIMEZONE_DIR)) {
    SD_MMC.mkdir(TIMEZONE_DIR);
  }

  if (SD_MMC.exists(TIMEZONE_FILE)) {
    SD_MMC.remove(TIMEZONE_FILE);
  }

  File f = SD_MMC.open(TIMEZONE_FILE, FILE_WRITE);
  if (!f) return false;

  f.println(kTimeZones[currentTimeZoneIndex].tzRule);
  f.close();
  return true;
}

void loadSavedTimeZone()
{
  uint8_t zoneIndex = DEFAULT_TIME_ZONE_INDEX;

  if (sd_ok && SD_MMC.exists(TIMEZONE_FILE)) {
    File f = SD_MMC.open(TIMEZONE_FILE, FILE_READ);
    if (f) {
      String rule = f.readStringUntil('\n');
      rule.trim();
      f.close();

      const int8_t found = findTimeZoneIndex(rule);
      if (found >= 0) {
        zoneIndex = found;
      }
    }
  }

  applyTimeZone(zoneIndex, false);

  if (uic_TimeZoneManager) {
    lv_roller_set_selected(
      uic_TimeZoneManager,
      currentTimeZoneIndex,
      LV_ANIM_OFF
    );
  }
}

void setupTimeZoneRoller()
{
  if (!uic_TimeZoneManager) return;

  String options;
  options.reserve(512);

  for (uint8_t i = 0; i < getTimeZoneCount(); i++) {
    options += kTimeZones[i].label;
    if (i + 1 < getTimeZoneCount()) {
      options += "\n";
    }
  }

  lv_roller_set_options(
    uic_TimeZoneManager,
    options.c_str(),
    LV_ROLLER_MODE_NORMAL
  );
  lv_roller_set_selected(
    uic_TimeZoneManager,
    currentTimeZoneIndex,
    LV_ANIM_OFF
  );
}

void updateClockUI()
{
  if (!isSystemTimeValid()) {
    if (uic_labelClockTopLine) {
      lv_label_set_text(uic_labelClockTopLine, "Time not set");
    }
    return;
  }

  time_t nowTs = time(nullptr);
  struct tm localTm;
  localtime_r(&nowTs, &localTm);

  char topLine[40];

  snprintf(
    topLine,
    sizeof(topLine),
    "%s. %02d. %s. %02d:%02d",
    kWeekdaysEn[localTm.tm_wday],
    localTm.tm_mday,
    kMonthsEn[localTm.tm_mon],
    localTm.tm_hour,
    localTm.tm_min
  );

  if (uic_labelClockTopLine) {
    lv_label_set_text(uic_labelClockTopLine, topLine);
  }
}

static uint8_t normalizeBrightnessPercent(int value)
{
  if (value < MIN_BRIGHTNESS_PERCENT) {
    return MIN_BRIGHTNESS_PERCENT;
  }
  if (value > 100) {
    return 100;
  }
  return static_cast<uint8_t>(value);
}

static uint8_t brightnessPercentToLevel(int percent)
{
  const uint8_t normalized = normalizeBrightnessPercent(percent);
  return static_cast<uint8_t>((normalized * 255) / 100);
}

static void applyDisplayBrightnessPercent(int percent, bool updateSlider)
{
  gBrightnessPercent = normalizeBrightnessPercent(percent);
  const uint8_t level = brightnessPercentToLevel(gBrightnessPercent);
  board_display_brightness(level);

  if (updateSlider && uic_SliderBrightness) {
    lv_slider_set_value(uic_SliderBrightness, gBrightnessPercent, LV_ANIM_OFF);
  }
}

static bool saveCurrentBrightness()
{
  if (!sd_ok) return false;

  if (!SD_MMC.exists(DISPLAY_DIR)) {
    SD_MMC.mkdir(DISPLAY_DIR);
  }

  if (SD_MMC.exists(DISPLAY_FILE)) {
    SD_MMC.remove(DISPLAY_FILE);
  }

  File f = SD_MMC.open(DISPLAY_FILE, FILE_WRITE);
  if (!f) return false;

  f.println(gBrightnessPercent);
  f.close();
  return true;
}

static void loadSavedBrightness()
{
  int32_t loadedPercent = DEFAULT_BRIGHTNESS_PERCENT;

  if (uic_SliderBrightness) {
    lv_slider_set_range(uic_SliderBrightness, MIN_BRIGHTNESS_PERCENT, 100);
  }

  if (sd_ok && SD_MMC.exists(DISPLAY_FILE)) {
    File f = SD_MMC.open(DISPLAY_FILE, FILE_READ);
    if (f) {
      String line = f.readStringUntil('\n');
      line.trim();
      f.close();

      if (line.length() > 0) {
        loadedPercent = line.toInt();
      }
    }
  }

  applyDisplayBrightnessPercent(loadedPercent, true);
}

static uint8_t normalizeDisplayThemeIndex(int themeIdx)
{
  if (themeIdx < UI_THEME_DEFAULT || themeIdx > UI_THEME_GREENTHEME) {
    return UI_THEME_DEFAULT;
  }
  return (uint8_t)themeIdx;
}

static bool saveDisplayThemeIndex(uint8_t themeIdx)
{
  if (!sd_ok) return false;

  themeIdx = normalizeDisplayThemeIndex(themeIdx);

  if (!SD_MMC.exists("/system")) {
    SD_MMC.mkdir("/system");
  }
  if (!SD_MMC.exists(DISPLAY_DIR)) {
    SD_MMC.mkdir(DISPLAY_DIR);
  }
  if (SD_MMC.exists("/system/display/theme.txt")) {
    SD_MMC.remove("/system/display/theme.txt");
  }

  File themeFile = SD_MMC.open("/system/display/theme.txt", FILE_WRITE);
  if (!themeFile) return false;
  themeFile.print(themeIdx);
  themeFile.close();
  return true;
}

void loadAndApplyDisplayTheme() {
  uint8_t loaded_theme = UI_THEME_DEFAULT; // Standardwert (Theme 0), falls Datei nicht existiert

  // 1. Theme von SD-Karte auslesen
  if (SD_MMC.exists("/system/display/theme.txt")) {
    File themeFile = SD_MMC.open("/system/display/theme.txt", FILE_READ);
    if (themeFile) {
      String content = themeFile.readStringUntil('\n');
      content.trim();
      loaded_theme = normalizeDisplayThemeIndex(content.toInt());
      themeFile.close();
      Serial.printf("Loaded theme index from SD: %u\n", loaded_theme);
    }
  } else {
    Serial.println("No theme file found, using default (0)");
  }

  // 2. Das Theme in der Benutzeroberfläche aktivieren
  ui_theme_set(loaded_theme);
  refreshVisibleSdAppForThemeChange();

  // 3. Das Dropdown-Widget visuell auf das geladene Theme einstellen
  if (uic_DropdownTheme != NULL) {
    // Setzt das Dropdown auf den geladenen Index
    lv_dropdown_set_selected(uic_DropdownTheme, loaded_theme); 
    
    // Erzwingt, dass LVGL das Dropdown sofort neu zeichnet, um den Text zu aktualisieren
    lv_obj_invalidate(uic_DropdownTheme); 
    Serial.printf("Dropdown menu set to index: %u\n", loaded_theme);
  } else {
    Serial.println("Warning: uic_DropdownTheme not ready during boot setup!");
  }
}


static uint8_t wifiRssiToQualityPercent(int8_t rssi)
{
  if (rssi >= -50) return 100;
  if (rssi <= -90) return 0;
  return static_cast<uint8_t>(((rssi + 90) * 100) / 40);
}

static void recoverCredentialFileIfNeeded(const char * path, const char * backupPath)
{
  if (!gAudioReady || !sd_ok || path == NULL || backupPath == NULL) return;
  if (!SD_MMC.exists(path) && SD_MMC.exists(backupPath)) {
    SD_MMC.rename(backupPath, path);
  } else if (SD_MMC.exists(path) && SD_MMC.exists(backupPath)) {
    SD_MMC.remove(backupPath);
  }
}

static bool installMigratedCredentialFile(const char * path, const char * tempPath, const char * backupPath)
{
  if (path == NULL || tempPath == NULL || backupPath == NULL || !SD_MMC.exists(tempPath)) return false;

  if (SD_MMC.exists(backupPath)) SD_MMC.remove(backupPath);
  if (SD_MMC.exists(path) && !SD_MMC.rename(path, backupPath)) return false;

  if (SD_MMC.rename(tempPath, path)) {
    if (SD_MMC.exists(backupPath)) SD_MMC.remove(backupPath);
    return true;
  }

  if (SD_MMC.exists(backupPath)) SD_MMC.rename(backupPath, path);
  return false;
}

static bool decodeStoredCredential(const String& storedValue, String * plainText)
{
  if (plainText == NULL) return false;
  if (SecureCredentials::isEncrypted(storedValue)) {
    return SecureCredentials::decrypt(storedValue, plainText);
  }
  *plainText = storedValue;
  return true;
}

static bool saveWifiEnabledState(bool enabled)
{
  if (!sd_ok) return false;

  if (!SD_MMC.exists(WIFI_DIR)) {
    SD_MMC.mkdir(WIFI_DIR);
  }

  if (SD_MMC.exists(WIFI_ENABLED_FILE)) {
    SD_MMC.remove(WIFI_ENABLED_FILE);
  }

  File f = SD_MMC.open(WIFI_ENABLED_FILE, FILE_WRITE);
  if (!f) return false;

  f.println(enabled ? "1" : "0");
  f.close();
  return true;
}

static void loadWifiEnabledState()
{
  gWifiEnabled = false;

  if (sd_ok && SD_MMC.exists(WIFI_ENABLED_FILE)) {
    File f = SD_MMC.open(WIFI_ENABLED_FILE, FILE_READ);
    if (f) {
      String line = f.readStringUntil('\n');
      line.trim();
      f.close();
      gWifiEnabled = (line == "1" || line.equalsIgnoreCase("true"));
    }
  }
}

static void applyWifiBootUiState()
{
  if (!uic_WifiSwitch) return;

  if (gWifiEnabled) {
    lv_obj_add_state(uic_WifiSwitch, LV_STATE_CHECKED);
    if (uic_WifiSelectorDropdown) {
      lv_obj_clear_flag(uic_WifiSelectorDropdown, LV_OBJ_FLAG_HIDDEN);
    }
    if (uic_TextAreaWifiPassword) {
      lv_obj_clear_flag(uic_TextAreaWifiPassword, LV_OBJ_FLAG_HIDDEN);
    }
  } else {
    lv_obj_clear_state(uic_WifiSwitch, LV_STATE_CHECKED);
    if (uic_WifiSelectorDropdown) {
      lv_obj_add_flag(uic_WifiSelectorDropdown, LV_OBJ_FLAG_HIDDEN);
    }
    if (uic_TextAreaWifiPassword) {
      lv_obj_add_flag(uic_TextAreaWifiPassword, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

static void updateWifiSelectorDropdown()
{
  if (!uic_WifiSelectorDropdown || !gWifiEnabled) return;

  gScannedNetworkCount = 0;
  const int16_t networkCount = WiFi.scanNetworks();

  for (int16_t i = 0; i < networkCount; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) continue;

    const int8_t rssi = static_cast<int8_t>(constrain(WiFi.RSSI(i), -127, 0));
    int8_t existing = -1;

    for (uint8_t j = 0; j < gScannedNetworkCount; j++) {
      if (gScannedNetworks[j].ssid == ssid) {
        existing = j;
        break;
      }
    }

    if (existing >= 0) {
      if (rssi > gScannedNetworks[existing].rssi) {
        gScannedNetworks[existing].rssi = rssi;
      }
      continue;
    }

    if (gScannedNetworkCount >= MAX_SCANNED_NETWORKS) continue;

    gScannedNetworks[gScannedNetworkCount].ssid = ssid;
    gScannedNetworks[gScannedNetworkCount].rssi = rssi;
    gScannedNetworkCount++;
  }

  // Arduino-ESP32 keeps scan records allocated until they are explicitly
  // released. Keeping them would starve the later TLS connection.
  WiFi.scanDelete();

  for (uint8_t i = 0; i + 1 < gScannedNetworkCount; i++) {
    for (uint8_t j = i + 1; j < gScannedNetworkCount; j++) {
      if (gScannedNetworks[j].rssi > gScannedNetworks[i].rssi) {
        ScannedNetwork tmp = gScannedNetworks[i];
        gScannedNetworks[i] = gScannedNetworks[j];
        gScannedNetworks[j] = tmp;
      }
    }
  }

  if (gScannedNetworkCount == 0) {
    lv_dropdown_set_options(uic_WifiSelectorDropdown, "Kein WLAN gefunden");
    lv_dropdown_set_selected(uic_WifiSelectorDropdown, 0);
    return;
  }

  String options;
  for (uint8_t i = 0; i < gScannedNetworkCount; i++) {
    if (i > 0) options += "\n";
    options += gScannedNetworks[i].ssid;
    options += " (";
    options += String(wifiRssiToQualityPercent(gScannedNetworks[i].rssi));
    options += "%)";
  }

  lv_dropdown_set_options(uic_WifiSelectorDropdown, options.c_str());
  lv_dropdown_set_selected(uic_WifiSelectorDropdown, 0);
}

static void setupSleepButton()
{
  pinMode(SLEEP_BUTTON_GPIO, INPUT_PULLUP);
  gpio_set_direction(SLEEP_BUTTON_GPIO, GPIO_MODE_INPUT);
  gpio_set_pull_mode(SLEEP_BUTTON_GPIO, GPIO_PULLUP_ONLY);
  gpio_pulldown_dis(SLEEP_BUTTON_GPIO);
  gpio_pullup_en(SLEEP_BUTTON_GPIO);

  delay(10);
  gSleepButtonLastReading = digitalRead(SLEEP_BUTTON_GPIO);
  gSleepButtonStableState = gSleepButtonLastReading;
  gSleepButtonReleaseLevel = gSleepButtonStableState;
  gSleepButtonPressLevel = gSleepButtonReleaseLevel == HIGH ? LOW : HIGH;
  gSleepButtonLastChangeMs = millis();

  Serial.printf(
    "Sleep button GPIO%d ready: idle=%s, first edge learns pressed level\n",
    static_cast<int>(SLEEP_BUTTON_GPIO),
    gSleepButtonStableState == HIGH ? "HIGH" : "LOW"
  );
}

static bool hasUninterruptibleProcess()
{
  return OTARecovery_IsBusy() || gFAppAudioPlaying;
}

static gpio_int_type_t getSleepButtonWakeInterrupt()
{
  return gSleepButtonPressLevel == HIGH ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL;
}

static void setDisplayPower(bool enabled)
{
  if (enabled) {
    if (!gDisplaySuspended) return;

    gDisplaySuspended = false;
    board_display_power(true);
    applyDisplayBrightnessPercent(gBrightnessPercent, true);
    lv_obj_invalidate(lv_scr_act());
    lv_timer_handler();
    Serial.println("Display eingeschaltet");
    return;
  }

  if (gDisplaySuspended) return;

  lv_timer_handler();
  board_display_power(false);
  board_display_brightness(0);
  gDisplaySuspended = true;
  Serial.println("Display ausgeschaltet");
}

static bool waitForSleepButtonRelease(unsigned long timeoutMs)
{
  const unsigned long startMs = millis();
  while (digitalRead(SLEEP_BUTTON_GPIO) == gSleepButtonPressLevel) {
    if (millis() - startMs >= timeoutMs) {
      return false;
    }
    delay(10);
  }

  delay(SLEEP_BUTTON_DEBOUNCE_MS);
  gSleepButtonLastReading = digitalRead(SLEEP_BUTTON_GPIO);
  gSleepButtonStableState = gSleepButtonLastReading;
  gSleepButtonReleaseLevel = gSleepButtonStableState;
  gSleepButtonLastChangeMs = millis();
  return true;
}

static bool waitForSleepButtonLongPress(unsigned long holdMs)
{
  const unsigned long startMs = millis();

  while (digitalRead(SLEEP_BUTTON_GPIO) == gSleepButtonPressLevel) {
    if (millis() - startMs >= holdMs) {
      Serial.println("Sleep button long press erkannt");
      return true;
    }
    delay(10);
  }

  delay(SLEEP_BUTTON_DEBOUNCE_MS);
  gSleepButtonLastReading = digitalRead(SLEEP_BUTTON_GPIO);
  gSleepButtonStableState = gSleepButtonLastReading;
  gSleepButtonReleaseLevel = gSleepButtonStableState;
  gSleepButtonLastChangeMs = millis();
  return false;
}

static void enterButtonSleep(bool forceMcuSleep)
{
  if (!gDisplaySuspended) {
    setDisplayPower(false);
  }

  const unsigned long releaseTimeout = forceMcuSleep
    ? SLEEP_BUTTON_LONG_PRESS_RELEASE_TIMEOUT_MS
    : SLEEP_BUTTON_RELEASE_TIMEOUT_MS;

  if (!waitForSleepButtonRelease(releaseTimeout)) {
    Serial.println("Sleep abgebrochen: Button wurde nicht losgelassen");
    return;
  }

  if (!forceMcuSleep && !USE_REAL_MCU_SLEEP) {
    Serial.println("MCU-Sleep deaktiviert: GPIO52 bleibt im sicheren Display-Off-Modus");
    return;
  }

  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);

  const esp_err_t gpioWakeResult = gpio_wakeup_enable(SLEEP_BUTTON_GPIO, getSleepButtonWakeInterrupt());
  const esp_err_t sleepWakeResult = esp_sleep_enable_gpio_wakeup();

  if (gpioWakeResult == ESP_OK && sleepWakeResult == ESP_OK) {
    Serial.println("Gehe in Light Sleep per Long Press");
    Serial.flush();
    esp_light_sleep_start();
  } else {
    Serial.printf(
      "Light-Sleep-Wakeup fehlgeschlagen: gpio=%d sleep=%d\n",
      static_cast<int>(gpioWakeResult),
      static_cast<int>(sleepWakeResult)
    );
  }

  gpio_wakeup_disable(SLEEP_BUTTON_GPIO);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
  last_tick = millis();
  setDisplayPower(true);
  waitForSleepButtonRelease(SLEEP_BUTTON_RELEASE_TIMEOUT_MS);
}

static void handleSleepButton()
{
  const bool reading = digitalRead(SLEEP_BUTTON_GPIO);

  if (reading != gSleepButtonLastReading) {
    gSleepButtonLastReading = reading;
    gSleepButtonLastChangeMs = millis();
    Serial.printf(
      "Sleep button GPIO%d changed: %s\n",
      static_cast<int>(SLEEP_BUTTON_GPIO),
      reading == HIGH ? "HIGH" : "LOW"
    );
  }

  if (millis() - gSleepButtonLastChangeMs < SLEEP_BUTTON_DEBOUNCE_MS) {
    return;
  }

  if (reading == gSleepButtonStableState) {
    return;
  }

  const bool previousStableState = gSleepButtonStableState;
  gSleepButtonStableState = reading;

  if (gDisplaySuspended) {
    if (gSleepButtonStableState != gSleepButtonPressLevel) {
      return;
    }

    if (waitForSleepButtonLongPress(SLEEP_BUTTON_LONG_PRESS_MS)) {
      if (hasUninterruptibleProcess()) {
        Serial.println("Long-Press Light Sleep blockiert: Update oder Musik laeuft");
        waitForSleepButtonRelease(SLEEP_BUTTON_LONG_PRESS_RELEASE_TIMEOUT_MS);
        return;
      }

      gSleepAfterBusy = false;
      enterButtonSleep(true);
      return;
    }

    gSleepAfterBusy = false;
    setDisplayPower(true);
    return;
  }

  gSleepButtonPressLevel = gSleepButtonStableState;
  gSleepButtonReleaseLevel = previousStableState;
  Serial.printf(
    "Sleep button press learned: pressed=%s released=%s\n",
    gSleepButtonPressLevel == HIGH ? "HIGH" : "LOW",
    gSleepButtonReleaseLevel == HIGH ? "HIGH" : "LOW"
  );

  setDisplayPower(false);

  if (hasUninterruptibleProcess()) {
    gSleepAfterBusy = true;
    Serial.println("Sleep wartet: Update oder Musik laeuft");
    return;
  }

  if (waitForSleepButtonLongPress(SLEEP_BUTTON_LONG_PRESS_MS)) {
    gSleepAfterBusy = false;
    enterButtonSleep(true);
    return;
  }

  gSleepAfterBusy = false;
  enterButtonSleep(false);
}

extern "C" void SaveTimeZone_Data(lv_event_t * e)
{
  (void)e;
  if (!uic_TimeZoneManager) return;

  int selected = lv_roller_get_selected(uic_TimeZoneManager);
  applyTimeZone(selected, true);

  if (saveCurrentTimeZone()) {
    Serial.println("Zeitzone gespeichert");
  } else {
    Serial.println("Zeitzone nicht gespeichert (SD nicht bereit?)");
  }

  updateClockUI();
}

extern "C" void SaveDisplaySettings_Data(lv_event_t * e)
{
  (void)e;
  
  if (!uic_SliderBrightness || !uic_DropdownTheme) {
    Serial.println("Display settings not saved: slider or dropdown unavailable");
    return;
  }

  // === 1. HELLIGKEIT VERARBEITEN (Dein Code) ===
  lv_slider_set_range(uic_SliderBrightness, MIN_BRIGHTNESS_PERCENT, 100);
  int sliderPercent = lv_slider_get_value(uic_SliderBrightness);
  sliderPercent = normalizeBrightnessPercent(sliderPercent);
  applyDisplayBrightnessPercent(sliderPercent, true);

  const uint8_t brightness = brightnessPercentToLevel(sliderPercent);

  if (saveCurrentBrightness()) {
    Serial.println("Display brightness saved to /system/display/brightness.txt");
  } else {
    Serial.println("Display brightness applied but not saved (SD not ready?)");
  }

  Serial.printf(
    "Display brightness saved: slider=%d%% -> brightness=%u\n",
    sliderPercent,
    static_cast<unsigned>(brightness)
  );

  // === 2. NEU: THEME AUS DROPDOWN AUSLESEN & ANWENDEN ===
  uint8_t selected_theme = normalizeDisplayThemeIndex(lv_dropdown_get_selected(uic_DropdownTheme));
  ui_theme_set(selected_theme);
  refreshVisibleSdAppForThemeChange();
  Serial.printf("Display theme applied: index=%u\n", selected_theme);

  // === 3. NEU: THEME AUF SD-KARTE SPEICHERN ===
  if (saveDisplayThemeIndex(selected_theme)) {
    Serial.println("Display theme saved to /system/display/theme.txt");
  } else {
    Serial.println("Display theme applied but not saved (SD not ready?)");
  }
}



/* ================= Boot Progress ================= */
int mapPercent(int value, int inMin, int inMax, int outMin, int outMax)
{
  return outMin + (value - inMin) * (outMax - outMin) / (inMax - inMin);
}

void bootProgress(uint8_t percent, const char* text)
{
  lv_tick_inc(20);

  lv_bar_set_value(uic_BootProgressBar, percent, LV_ANIM_ON);
  lv_label_set_text(uic_BootProgressLabel, text);

  lv_timer_handler();
  delay(20);
}

static bool ensureAppsDirectory()
{
  if (!sd_ok) return false;
  if (SD_MMC.exists(APPS_DIR)) return true;

  if (SD_MMC.mkdir(APPS_DIR)) {
    Serial.println("Ordner /apps erstellt");
    return true;
  }

  Serial.println("Ordner /apps konnte nicht erstellt werden");
  return false;
}

static String pathBasename(const String& path)
{
  int slash = path.lastIndexOf('/');
  if (slash >= 0 && slash + 1 < path.length()) {
    return path.substring(slash + 1);
  }
  return path;
}

static void clearLauncherPage(lv_obj_t * page)
{
  if (page == NULL) return;

  lv_obj_t * child = lv_obj_get_child(page, 0);
  while (child != NULL) {
    lv_obj_del(child);
    child = lv_obj_get_child(page, 0);
  }
}

static void clearAppContentArea()
{
  // app.close gets a final bounded execution window before UI objects vanish.
  gFAppRuntime.shutdown();
  if (gFAppAudioPlaying) stopFAppAudio();
  gFAppEventBridge.clear();
  resetFAppKeyboardBindings();
  // Registry entries must never outlive their LVGL objects.
  gFAppUiRegistry.clear();
  gFAppUiApi.clearFileContext();
  gFAppLoader.reset();
  gFAppErrorShown = false;

  if (uic_AppContentArea == NULL) return;

  lv_obj_t * child = lv_obj_get_child(uic_AppContentArea, 0);
  while (child != NULL) {
    lv_obj_del(child);
    child = lv_obj_get_child(uic_AppContentArea, 0);
  }
}

static lv_obj_t * getLauncherSlotByIndex(int index)
{
  switch (index) {
    case 0: return ui_AppL1;
    case 1: return ui_AppL2;
    case 2: return ui_AppL3;
    case 3: return ui_AppL4;
    case 4: return ui_AppL5;
    case 5: return ui_AppL6;
    case 6: return ui_AppL7;
    default: return NULL;
  }
}

static bool parseAppManifestFile(const String& folderPath, LauncherAppEntry * app)
{
  FAppManifest manifest;
  if (manifest.load(SD_MMC, (folderPath + "/app.json").c_str()) != FAppManifestStatus::Ready ||
      strcmp(manifest.type(), "email") == 0) return false;
  app->displayName = manifest.name();
  app->iconText = manifest.icon();
  return true;
}

static void loadAppsFromSdCard()
{
  // Native Email is registered in firmware, not on the SD card.
  gLauncherAppCount = 1;
  LauncherAppEntry &email = gLauncherApps[0];
  email.folderName = "email";
  email.displayName = "E-Mail";
  email.iconText = "@";

  if (!sd_ok) return;
  if (!ensureAppsDirectory()) return;

  File root = SD_MMC.open(APPS_DIR);
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return;
  }

  File entry = root.openNextFile();
  while (entry && gLauncherAppCount < MAX_INSTALLED_APPS) {
    if (entry.isDirectory()) {
      String folderName = pathBasename(String(entry.name()));
      folderName.trim();

      if (folderName.length() > 0 && folderName.length() <= 80 &&
          !folderName.startsWith(".") && folderName.indexOf("..") < 0 &&
          !folderName.equalsIgnoreCase("email")) {
        bool safe = true;
        for (byte i = 0; i < folderName.length(); ++i) {
          const char c = folderName[i];
          if (!isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_' && c != '.') {
            safe = false;
            break;
          }
        }
        if (safe) {
          LauncherAppEntry &app = gLauncherApps[gLauncherAppCount];
          app.folderName = folderName;
          if (parseAppManifestFile(String(APPS_DIR) + "/" + folderName, &app)) ++gLauncherAppCount;
        }
      }
    }
    entry.close();
    entry = root.openNextFile();
  }

  root.close();
}

static bool readTextFileLimited(const String& path, String * out, size_t maxLen)
{
  if (out == NULL) return false;
  out->remove(0);
  if (!SD_MMC.exists(path)) return false;

  File f = SD_MMC.open(path, FILE_READ);
  if (!f) return false;

  while (f.available()) {
    *out += (char)f.read();
    if (out->length() >= maxLen) {
      break;
    }
  }
  f.close();
  return true;
}

static String decodeEscapedText(const String& text)
{
  String out;
  out.reserve(text.length());

  bool escaping = false;
  for (size_t i = 0; i < text.length(); i++) {
    char c = text[i];
    if (escaping) {
      if (c == 'n') out += '\n';
      else if (c == 't') out += '\t';
      else out += c;
      escaping = false;
    } else if (c == '\\') {
      escaping = true;
    } else {
      out += c;
    }
  }

  if (escaping) out += '\\';
  return out;
}

static String getUiField(const String& line, const char* key)
{
  String needle = String(key) + "=";
  int start = line.indexOf(needle);
  if (start < 0) return "";

  start += needle.length();
  int end = line.indexOf(';', start);
  if (end < 0) end = line.length();

  String value = line.substring(start, end);
  value.trim();
  return value;
}

static int getUiFieldInt(const String& line, const char* key, int defaultValue)
{
  String value = getUiField(line, key);
  if (value.length() == 0) return defaultValue;
  return value.toInt();
}

static uint32_t getUiFieldColor(const String& line, const char* key, uint32_t defaultValue)
{
  String value = getUiField(line, key);
  if (value.length() == 0) return defaultValue;

  value.trim();
  value.toLowerCase();

  if (value == "theme" || value == "accent" || value == "main" || value == "main_theme") {
    return (uint32_t)ui_get_theme_value(_ui_theme_color_MainTheme);
  }

  if (value == "surface" || value == "theme_surface" || value == "panel") {
    const uint32_t accent = (uint32_t)ui_get_theme_value(_ui_theme_color_MainTheme);
    const uint8_t ar = (accent >> 16) & 0xFF;
    const uint8_t ag = (accent >> 8) & 0xFF;
    const uint8_t ab = accent & 0xFF;
    const uint32_t white = 0xFFFFFF;
    const uint8_t wr = (white >> 16) & 0xFF;
    const uint8_t wg = (white >> 8) & 0xFF;
    const uint8_t wb = white & 0xFF;
    const uint32_t accentWeight = 230; // mostly white, with a light tint of the accent color
    const uint32_t whiteWeight = 255 - accentWeight;
    return ((ar * accentWeight + wr * whiteWeight) / 255u << 16)
         | ((ag * accentWeight + wg * whiteWeight) / 255u << 8)
         |  ((ab * accentWeight + wb * whiteWeight) / 255u);
  }

  if (value == "contrast" || value == "theme_contrast" || value == "text") {
    const uint32_t accent = (uint32_t)ui_get_theme_value(_ui_theme_color_MainTheme);
    const uint8_t r = (accent >> 16) & 0xFF;
    const uint8_t g = (accent >> 8) & 0xFF;
    const uint8_t b = accent & 0xFF;
    const uint16_t brightness = (uint16_t)((r * 299u + g * 587u + b * 114u) / 1000u);
    return (brightness > 160u) ? 0x000000u : 0xFFFFFFu;
  }

  if (value.startsWith("0x") || value.startsWith("0X")) {
    value = value.substring(2);
  }
  char buf[16];
  value.toCharArray(buf, sizeof(buf));
  char * endPtr = NULL;
  unsigned long parsed = strtoul(buf, &endPtr, 16);
  if (endPtr == buf) return defaultValue;
  return (uint32_t)parsed;
}

static bool getUiFieldBool(const String& line, const char* key, bool defaultValue)
{
  String value = getUiField(line, key);
  if (value.length() == 0) return defaultValue;

  value.toLowerCase();
  if (value == "1" || value == "true" || value == "yes" || value == "on") return true;
  if (value == "0" || value == "false" || value == "no" || value == "off") return false;
  return defaultValue;
}

static uint32_t getThemeAccentColor()
{
  return (uint32_t)ui_get_theme_value(_ui_theme_color_MainTheme);
}

static uint32_t getThemeSurfaceColor()
{
  const uint32_t accent = getThemeAccentColor();
  const uint8_t ar = (accent >> 16) & 0xFF;
  const uint8_t ag = (accent >> 8) & 0xFF;
  const uint8_t ab = accent & 0xFF;
  const uint32_t white = 0xFFFFFF;
  const uint8_t wr = (white >> 16) & 0xFF;
  const uint8_t wg = (white >> 8) & 0xFF;
  const uint8_t wb = white & 0xFF;
  const uint32_t accentWeight = 230; // mostly white, with a light tint of the accent color
  const uint32_t whiteWeight = 255 - accentWeight;
  return ((ar * accentWeight + wr * whiteWeight) / 255u << 16)
       | ((ag * accentWeight + wg * whiteWeight) / 255u << 8)
       |  ((ab * accentWeight + wb * whiteWeight) / 255u);
}

static uint32_t getThemeContrastColor(uint32_t color)
{
  const uint8_t r = (color >> 16) & 0xFF;
  const uint8_t g = (color >> 8) & 0xFF;
  const uint8_t b = color & 0xFF;
  const uint16_t brightness = (uint16_t)((r * 299u + g * 587u + b * 114u) / 1000u);
  return (brightness > 160u) ? 0x000000u : 0xFFFFFFu;
}

static const lv_font_t * getUiFont(const String& line, const lv_font_t * fallback)
{
  const int size = getUiFieldInt(line, "font", 0);
  switch (size) {
    case 20: return &lv_font_montserrat_20;
    case 24: return &lv_font_montserrat_24;
    case 40: return &lv_font_montserrat_40;
    default: return fallback;
  }
}

static lv_text_align_t getUiTextAlign(const String& line)
{
  String align = getUiField(line, "align");
  align.toLowerCase();
  if (align == "center") return LV_TEXT_ALIGN_CENTER;
  if (align == "right") return LV_TEXT_ALIGN_RIGHT;
  return LV_TEXT_ALIGN_LEFT;
}

static void resetFAppKeyboardBindings()
{
  gFAppKeyboards.reset();
}

static int getUiFieldPixels(const String& line, const char* key, int parent, int fallback)
{
  const String value = getUiField(line, key);
  return fos_layout_pixels(value.c_str(), parent, fallback);
}


// These temporary name-to-LVGL-object maps used to take several kilobytes of
// loopTask stack while a click callback and fScript loader were still active.
struct FAppLayoutScratch {
  String keyboardTargetNames[FAppKeyboardController::kCapacity];
  lv_obj_t * pendingKeyboards[FAppKeyboardController::kCapacity] = {};
  String namedObjectNames[FAppUiRegistry::kCapacity];
  lv_obj_t * namedObjects[FAppUiRegistry::kCapacity] = {};
};

static bool renderAppLayout(const LauncherAppEntry& app, const FAppManifest& manifest)
{
  resetFAppKeyboardBindings();
  String layoutPath = String(APPS_DIR) + "/" + app.folderName + "/" + manifest.layout();
  String layoutText;
  if (!readTextFileLimited(layoutPath, &layoutText, 32000)) {
    return false;
  }

  lv_obj_set_style_bg_color(uic_AppContentArea, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_bg_opa(uic_AppContentArea, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_clear_flag(uic_AppContentArea, LV_OBJ_FLAG_SCROLLABLE);
  if (manifest.scrollable()) {
    lv_obj_add_flag(uic_AppContentArea, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(uic_AppContentArea, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(uic_AppContentArea, LV_SCROLLBAR_MODE_AUTO);
  } else {
    lv_obj_set_scrollbar_mode(uic_AppContentArea, LV_SCROLLBAR_MODE_OFF);
  }

  gFAppKeyboards.configure(uic_AppContentArea);
  Serial.println("[FAPP-KB2] Layout keyboard loader v2");
  std::unique_ptr<FAppLayoutScratch> scratch(new (std::nothrow) FAppLayoutScratch());
  if (!scratch) {
    Serial.println("[FAPP] Layout scratch allocation failed (out of RAM).");
    return false;
  }
  uint8_t pendingKeyboardCount = 0;
  int lineStart = 0;
  uint16_t nextObjectId = 1;
  size_t namedObjectCount = 0;
  bool createdAny = false;
  while (lineStart >= 0 && lineStart < (int)layoutText.length()) {
    int lineEnd = layoutText.indexOf('\n', lineStart);
    if (lineEnd < 0) lineEnd = layoutText.length();

    String line = layoutText.substring(lineStart, lineEnd);
    line.trim();
    if (line.length() > 0 && !line.startsWith("#")) {
      String type = getUiField(line, "type");
      type.toLowerCase();

      String text = decodeEscapedText(getUiField(line, "text"));
      uint32_t defaultBg = 0x000000;
      if (type == "button") defaultBg = getThemeAccentColor();
      uint32_t bg = getUiFieldColor(line, "bg", defaultBg);
      uint32_t fgDefault = 0x000000;
      if (type == "button" || type == "panel" || type == "textarea" || type == "checkbox" || type == "switch") {
        fgDefault = getThemeContrastColor(bg);
      }
      uint32_t fg = getUiFieldColor(line, "fg", fgDefault);
      String sourceId = getUiField(line, "id");
      String parentId = getUiField(line, "parent");
      String targetId = getUiField(line, "target");
      lv_obj_t * parentObject = uic_AppContentArea;
      for (size_t objectIndex = 0; objectIndex < namedObjectCount; ++objectIndex) {
        if (parentId.length() > 0 && scratch->namedObjectNames[objectIndex] == parentId) {
          parentObject = scratch->namedObjects[objectIndex];
        }
      }
      lv_obj_update_layout(parentObject);
      const int layoutWidth = lv_obj_get_content_width(parentObject);
      const int layoutHeight = lv_obj_get_content_height(parentObject);
      int x = getUiFieldPixels(line, "x", layoutWidth, 0);
      int y = getUiFieldPixels(line, "y", layoutHeight, 0);
      int w = getUiFieldPixels(line, "w", layoutWidth, 220);
      int h = getUiFieldPixels(line, "h", layoutHeight, 50);
      lv_obj_t * createdObject = NULL;
      FAppUiObjectType createdObjectType = FAppUiObjectType::Unknown;

      if (type == "label") {
        lv_obj_t * obj = lv_label_create(parentObject);
        lv_label_set_text(obj, text.c_str());
        if (getUiField(line, "h").length() > 0 && h > 0) lv_obj_set_height(obj, h);
        if (w > 0) {
          lv_obj_set_width(obj, w);
          lv_label_set_long_mode(obj, LV_LABEL_LONG_WRAP);
        }
        lv_obj_set_pos(obj, x, y);
        lv_obj_set_style_text_color(obj, lv_color_hex(fg), LV_PART_MAIN | LV_STATE_DEFAULT);
        const lv_font_t * font = getUiFont(line, NULL);
        if (font != NULL) lv_obj_set_style_text_font(obj, font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(obj, getUiTextAlign(line), LV_PART_MAIN | LV_STATE_DEFAULT);
        createdObject = obj;
        createdObjectType = FAppUiObjectType::Label;
      } else if (type == "button") {
        lv_obj_t * btn = lv_btn_create(parentObject);
        lv_obj_set_size(btn, w, h);
        lv_obj_set_pos(btn, x, y);
        lv_obj_set_style_bg_color(btn, lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (getUiFieldBool(line, "native_style", false) && getUiField(line, "bg") == "theme") {
          ui_object_set_themeable_style_property(btn, LV_PART_MAIN | LV_STATE_DEFAULT, LV_STYLE_BG_COLOR, _ui_theme_color_MainTheme);
          ui_object_set_themeable_style_property(btn, LV_PART_MAIN | LV_STATE_DEFAULT, LV_STYLE_BG_OPA, _ui_theme_alpha_MainTheme);
        }

        lv_obj_t * label = lv_label_create(btn);
        lv_label_set_text(label, text.c_str());
        lv_obj_set_style_text_color(label, lv_color_hex(fg), LV_PART_MAIN | LV_STATE_DEFAULT);
        const lv_font_t * font = getUiFont(line, NULL);
        if (font != NULL) lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_center(label);
        createdObject = btn;
        createdObjectType = FAppUiObjectType::Button;
      } else if (type == "slider") {
        lv_obj_t * slider = lv_slider_create(parentObject);
        lv_obj_set_size(slider, w, h);
        lv_obj_set_pos(slider, x, y);
        int minimum = getUiFieldInt(line, "min", 0);
        int maximum = getUiFieldInt(line, "max", 100);
        if (minimum < -32768 || maximum > 32767 || minimum >= maximum) { minimum = 0; maximum = 100; }
        lv_slider_set_range(slider, minimum, maximum);
        lv_slider_set_value(slider, getUiFieldInt(line, "value", 0), LV_ANIM_OFF);
        ui_object_set_themeable_style_property(slider, LV_PART_INDICATOR | LV_STATE_DEFAULT, LV_STYLE_BG_COLOR, _ui_theme_color_MainTheme);
        ui_object_set_themeable_style_property(slider, LV_PART_KNOB | LV_STATE_DEFAULT, LV_STYLE_BG_COLOR, _ui_theme_color_MainTheme);
        createdObject = slider;
        createdObjectType = FAppUiObjectType::Slider;
      } else if (type == "calendar") {
        lv_obj_t * calendar = lv_calendar_create(parentObject);
        if (calendar != NULL) {
          lv_obj_set_size(calendar, w, h);
          lv_obj_set_pos(calendar, x, y);
          lv_obj_set_style_bg_color(calendar, lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_bg_opa(calendar, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_text_color(calendar, lv_color_hex(fg), LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_text_color(calendar, lv_color_hex(0x8A8F9A), LV_PART_ITEMS | LV_STATE_DISABLED);
          lv_obj_set_style_text_color(calendar, lv_color_hex(fg), LV_PART_ITEMS | LV_STATE_DEFAULT);
          lv_obj_set_style_bg_opa(calendar, 0, LV_PART_ITEMS | LV_STATE_DEFAULT);
          lv_obj_set_style_border_width(calendar, 1, LV_PART_ITEMS | LV_STATE_DEFAULT);
          lv_obj_set_style_border_color(calendar, lv_color_hex(0x2E3340), LV_PART_ITEMS | LV_STATE_DEFAULT);
          lv_obj_set_style_bg_opa(calendar, 0, LV_PART_ITEMS | LV_STATE_CHECKED);
          lv_obj_set_style_border_width(calendar, 3, LV_PART_ITEMS | LV_STATE_CHECKED);
          ui_object_set_themeable_style_property(calendar, LV_PART_ITEMS | LV_STATE_CHECKED,
            LV_STYLE_BORDER_COLOR, _ui_theme_color_MainTheme);
          lv_obj_t * header = lv_calendar_header_arrow_create(calendar);
          if (header != NULL) {
            lv_obj_set_style_bg_opa(header, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_width(header, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_color(header, lv_color_hex(0xE7EAF0), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(header, &lv_font_montserrat_24, LV_PART_MAIN | LV_STATE_DEFAULT);
          }
          createdObject = calendar;
          createdObjectType = FAppUiObjectType::Calendar;
        }
      } else if (type == "tabview") {
        lv_obj_t * tabs = fos_tabview_create(parentObject, LV_DIR_TOP, getUiFieldPixels(line, "tab_height", h, 50));
        lv_obj_set_size(tabs, w, h);
        lv_obj_set_pos(tabs, x, y);
        lv_obj_set_style_bg_color(tabs, lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(tabs, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(tabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t * tabButtons = lv_tabview_get_tab_btns(tabs);
        lv_obj_set_style_bg_color(tabButtons, lv_color_hex(0x2A2A39), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(tabButtons, lv_color_hex(0x2A2A39), LV_PART_ITEMS | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(tabButtons, lv_color_hex(0xF1F3F7), LV_PART_ITEMS | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(tabButtons, lv_color_hex(0x23495F), LV_PART_ITEMS | LV_STATE_CHECKED);
        lv_obj_set_style_border_side(tabButtons, LV_BORDER_SIDE_BOTTOM, LV_PART_ITEMS | LV_STATE_CHECKED);
        lv_obj_set_style_border_width(tabButtons, 4, LV_PART_ITEMS | LV_STATE_CHECKED);
        const lv_font_t * font = getUiFont(line, NULL);
        if (font != NULL) lv_obj_set_style_text_font(lv_tabview_get_tab_btns(tabs), font, LV_PART_ITEMS | LV_STATE_DEFAULT);
        ui_object_set_themeable_style_property(lv_tabview_get_tab_btns(tabs), LV_PART_ITEMS | LV_STATE_CHECKED, LV_STYLE_TEXT_COLOR, _ui_theme_color_MainTheme);
        ui_object_set_themeable_style_property(lv_tabview_get_tab_btns(tabs), LV_PART_ITEMS | LV_STATE_CHECKED, LV_STYLE_BORDER_COLOR, _ui_theme_color_MainTheme);
        ui_object_set_themeable_style_property(lv_tabview_get_tab_btns(tabs), LV_PART_ITEMS | LV_STATE_CHECKED, LV_STYLE_BORDER_OPA, _ui_theme_alpha_MainTheme);
        createdObject = tabs;
        createdObjectType = FAppUiObjectType::TabView;
      } else if (type == "tab") {
        if (parentObject != uic_AppContentArea && lv_obj_check_type(parentObject, &lv_tabview_class)) {
          createdObject = lv_tabview_add_tab(parentObject, text.c_str());
          lv_obj_set_style_bg_color(createdObject, lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_bg_opa(createdObject, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_border_width(createdObject, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
          createdObjectType = FAppUiObjectType::Tab;
        } else if (sourceId.length() > 0) ++nextObjectId;
      } else if (type == "textarea") {
        lv_obj_t * ta = lv_textarea_create(parentObject);
        lv_obj_set_size(ta, w, h);
        lv_obj_set_pos(ta, x, y);
        lv_textarea_set_text(ta, text.c_str());
        String placeholder = decodeEscapedText(getUiField(line, "placeholder"));
        if (placeholder.length() > 0) lv_textarea_set_placeholder_text(ta, placeholder.c_str());
        lv_textarea_set_one_line(ta, getUiFieldBool(line, "one_line", false));
        lv_obj_set_height(ta, h); // one_line resets height to content; honor layout geometry
        const int maxLength = getUiFieldInt(line, "max_length", 0);
        if (maxLength > 0 && maxLength <= 1024) lv_textarea_set_max_length(ta, maxLength);
        const bool nativeStyle = getUiFieldBool(line, "native_style", false);
        if (!nativeStyle) {
          lv_obj_set_style_bg_color(ta, lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_bg_opa(ta, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_text_color(ta, lv_color_hex(fg), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        const lv_font_t * font = getUiFont(line, NULL);
        if (font != NULL) {
          lv_obj_set_style_text_font(ta, font, LV_PART_MAIN | LV_STATE_DEFAULT);
          if (nativeStyle) {
            lv_obj_set_style_text_font(ta, font, LV_PART_SELECTED | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(ta, font, LV_PART_CURSOR | LV_STATE_DEFAULT);
            lv_obj_set_style_text_font(ta, font, LV_PART_TEXTAREA_PLACEHOLDER | LV_STATE_DEFAULT);
          }
        }
        createdObject = ta;
        createdObjectType = FAppUiObjectType::TextArea;
      } else if (type == "switch") {
        lv_obj_t * sw = lv_switch_create(parentObject);
        lv_obj_set_pos(sw, x, y);
        lv_obj_set_style_bg_color(sw, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(sw, lv_color_hex(getThemeAccentColor()), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_INDICATOR | LV_STATE_CHECKED);
        if (getUiFieldBool(line, "value", false)) {
          lv_obj_add_state(sw, LV_STATE_CHECKED);
        }
        createdObject = sw;
        createdObjectType = FAppUiObjectType::Switch;
      } else if (type == "checkbox") {
        lv_obj_t * cb = lv_checkbox_create(parentObject);
        lv_obj_set_pos(cb, x, y);
        lv_checkbox_set_text(cb, text.c_str());
        lv_obj_set_style_text_color(cb, lv_color_hex(fg), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(cb, lv_color_hex(getThemeAccentColor()), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(cb, LV_OPA_COVER, LV_PART_INDICATOR | LV_STATE_CHECKED);
        if (getUiFieldBool(line, "value", false)) {
          lv_obj_add_state(cb, LV_STATE_CHECKED);
        }
        createdObject = cb;
        createdObjectType = FAppUiObjectType::CheckBox;
      } else if (type == "panel") {
        lv_obj_t * panel = lv_obj_create(parentObject);
        if (getUiFieldBool(line, "styleless", false)) lv_obj_remove_style_all(panel);
        lv_obj_set_size(panel, w, h);
        lv_obj_set_pos(panel, x, y);
        lv_obj_set_style_bg_color(panel, lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
        createdObject = panel;
        createdObjectType = FAppUiObjectType::Panel;
      } else if (type == "roller") {
        lv_obj_t * roller = lv_roller_create(parentObject);
        lv_roller_set_options(roller, text.c_str(), LV_ROLLER_MODE_NORMAL);
        lv_obj_set_size(roller, w, h);
        lv_obj_set_pos(roller, x, y);
        int rows = getUiFieldInt(line, "rows", 0);
        if (rows >= 1 && rows <= 15) lv_roller_set_visible_row_count(roller, static_cast<uint8_t>(rows));
        const lv_font_t * font = getUiFont(line, NULL);
        if (font != NULL) {
          lv_obj_set_style_text_font(roller, font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(roller, font, LV_PART_SELECTED | LV_STATE_DEFAULT);
        }
        if (!getUiFieldBool(line, "native_style", false)) {
          lv_obj_set_style_bg_color(roller, lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_bg_opa(roller, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_text_color(roller, lv_color_hex(fg), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        // The selected row follows the fOS theme even with native_style=true.
        ui_object_set_themeable_style_property(roller, LV_PART_SELECTED | LV_STATE_DEFAULT, LV_STYLE_BG_COLOR, _ui_theme_color_MainTheme);
        ui_object_set_themeable_style_property(roller, LV_PART_SELECTED | LV_STATE_DEFAULT, LV_STYLE_BG_OPA, _ui_theme_alpha_MainTheme);
        if (getUiField(line, "align").length() > 0)
          lv_obj_set_style_text_align(roller, getUiTextAlign(line), LV_PART_MAIN | LV_STATE_DEFAULT);
        createdObject = roller;
        createdObjectType = FAppUiObjectType::Roller;
      } else if (type == "dropdown") {
        lv_obj_t * dropdown = lv_dropdown_create(parentObject);
        lv_dropdown_set_options(dropdown, text.c_str());
        lv_obj_set_size(dropdown, w, h);
        lv_obj_set_pos(dropdown, x, y);
        const lv_font_t * font = getUiFont(line, NULL);
        if (font != NULL) {
          lv_obj_set_style_text_font(dropdown, font, LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_text_font(dropdown, font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
          lv_obj_set_style_text_font(lv_dropdown_get_list(dropdown), font, LV_PART_MAIN | LV_STATE_DEFAULT);
          lv_obj_set_style_text_font(lv_dropdown_get_list(dropdown), font, LV_PART_SELECTED | LV_STATE_DEFAULT);
        }
        lv_obj_set_style_bg_color(dropdown, lv_color_hex(bg), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(dropdown, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(dropdown, lv_color_hex(fg), LV_PART_MAIN | LV_STATE_DEFAULT);
        ui_object_set_themeable_style_property(lv_dropdown_get_list(dropdown), LV_PART_SELECTED | LV_STATE_CHECKED, LV_STYLE_BG_COLOR, _ui_theme_color_MainTheme);
        ui_object_set_themeable_style_property(lv_dropdown_get_list(dropdown), LV_PART_SELECTED | LV_STATE_CHECKED, LV_STYLE_BG_OPA, _ui_theme_alpha_MainTheme);
        createdObject = dropdown;
        createdObjectType = FAppUiObjectType::DropDown;
      } else if (type == "keyboard") {
        // Keyboards are independent overlays. Their logical parent still
        // controls coordinates and visibility, but cannot clip their keys.
        if (getUiField(line, "w").length() == 0) w = layoutWidth;
        if (getUiField(line, "h").length() == 0) h = 197;
        if (getUiField(line, "y").length() == 0) y = layoutHeight - h;
        lv_obj_t * keyboard = gFAppKeyboards.create(
          parentObject, x, y, w, h, getUiFieldBool(line, "hidden", false));
        if (keyboard != NULL) {
          const lv_font_t * font = getUiFont(line, NULL);
          if (font != NULL) lv_obj_set_style_text_font(keyboard, font, LV_PART_ITEMS | LV_STATE_DEFAULT);
          scratch->pendingKeyboards[pendingKeyboardCount] = keyboard;
          scratch->keyboardTargetNames[pendingKeyboardCount++] = targetId;
          Serial.printf("[FAPP-KB2] Created '%s', target='%s', requested=%d,%d %dx%d\n",
            sourceId.c_str(), targetId.c_str(), x, y, w, h);
          createdObject = keyboard;
          createdObjectType = FAppUiObjectType::Keyboard;
        } else {
          Serial.printf("[FAPP-KB2] Cannot create keyboard '%s' (limit/size/allocation).\n", sourceId.c_str());
          if (sourceId.length() > 0) ++nextObjectId;
        }
      } else if (type == "canvas") {
        if (w > 0 && h > 0 && w <= 1024 && h <= 600) {
          const size_t pixelCount = static_cast<size_t>(w) * static_cast<size_t>(h);
          uint16_t * pixels = static_cast<uint16_t *>(heap_caps_malloc(
            pixelCount * 2U, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
          if (pixels == NULL) {
            Serial.printf("[FAPP] Canvas '%s': not enough PSRAM for %dx%d pixels.\n", sourceId.c_str(), w, h);
          } else {
            lv_obj_t * canvas = lv_canvas_create(parentObject);
            lv_canvas_set_buffer(canvas, pixels, w, h, LV_COLOR_FORMAT_RGB565);
            lv_canvas_fill_bg(canvas, lv_color_hex(bg), LV_OPA_COVER);
            lv_obj_set_pos(canvas, x, y);
            // lv_canvas derives from the image widget and is not guaranteed
            // to be an input target. Make touch handling explicit on hardware.
            lv_obj_add_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_flag(canvas, LV_OBJ_FLAG_PRESS_LOCK);
            lv_obj_clear_flag(canvas, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_clear_flag(canvas, LV_OBJ_FLAG_GESTURE_BUBBLE);
            lv_obj_add_event_cb(canvas, [](lv_event_t * event) {
              void * buffer = lv_event_get_user_data(event);
              if (buffer != NULL) heap_caps_free(buffer);
            }, LV_EVENT_DELETE, pixels);
            createdObject = canvas;
            createdObjectType = FAppUiObjectType::Canvas;
          }
        }
        // Keep later numeric object IDs aligned with fosc even when this
        // canvas cannot be allocated on a device without enough PSRAM.
        if (createdObject == NULL && sourceId.length() > 0) ++nextObjectId;
      }

      if (createdObject != NULL) {
        createdAny = true;
        const int radius = getUiFieldInt(line, "radius", -1);
        if (radius >= 0) lv_obj_set_style_radius(createdObject, radius, LV_PART_MAIN | LV_STATE_DEFAULT);
        const int pad = getUiFieldPixels(line, "pad", layoutWidth, -1);
        if (pad >= 0) lv_obj_set_style_pad_all(createdObject, pad, LV_PART_MAIN | LV_STATE_DEFAULT);
        const int borderWidth = getUiFieldInt(line, "border", -1);
        if (borderWidth >= 0) lv_obj_set_style_border_width(createdObject, borderWidth, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (!getUiFieldBool(line, "clickable", true)) lv_obj_clear_flag(createdObject, LV_OBJ_FLAG_CLICKABLE);
        if (!getUiFieldBool(line, "scrollable", true)) lv_obj_clear_flag(createdObject, LV_OBJ_FLAG_SCROLLABLE);
        if (getUiFieldBool(line, "hidden", false)) lv_obj_add_flag(createdObject, LV_OBJ_FLAG_HIDDEN);
        else if (createdObjectType == FAppUiObjectType::Keyboard) lv_obj_move_foreground(createdObject);
        if (sourceId.length() > 0) {
          if (!gFAppUiRegistry.registerObject(nextObjectId, createdObject, createdObjectType)) {
            Serial.printf("[FAPP] UI registry full or duplicate object ID: %u\n", nextObjectId);
          } else {
            // The textual name is deliberately not retained in RAM. fosc will
            // resolve it to the same named-object order during compilation.
            Serial.printf("[FAPP] UI object '%s' -> %u\n", sourceId.c_str(), nextObjectId);
          }
          if (namedObjectCount < FAppUiRegistry::kCapacity) {
            scratch->namedObjectNames[namedObjectCount] = sourceId;
            scratch->namedObjects[namedObjectCount] = createdObject;
            ++namedObjectCount;
          }
          ++nextObjectId;
        }
      }
    }

    if (lineEnd >= (int)layoutText.length()) break;
    lineStart = lineEnd + 1;
  }

  // Resolve targets after every named object has been created. Keyboard
  // declarations can now precede their textarea without losing the binding.
  for (uint8_t keyboardIndex = 0; keyboardIndex < pendingKeyboardCount; ++keyboardIndex) {
    lv_obj_t * targetObject = NULL;
    for (size_t objectIndex = 0; objectIndex < namedObjectCount; ++objectIndex) {
      if (scratch->namedObjectNames[objectIndex] == scratch->keyboardTargetNames[keyboardIndex]) {
        targetObject = scratch->namedObjects[objectIndex];
        break;
      }
    }
    const bool bound = gFAppKeyboards.bind(scratch->pendingKeyboards[keyboardIndex], targetObject);
    Serial.printf("[FAPP-KB2] Target '%s': %s\n", scratch->keyboardTargetNames[keyboardIndex].c_str(),
      bound ? "bound" : "missing or not a textarea");
  }
  gFAppKeyboards.update();
  for (uint8_t keyboardIndex = 0; keyboardIndex < pendingKeyboardCount; ++keyboardIndex) {
    lv_area_t bounds;
    lv_obj_get_coords(scratch->pendingKeyboards[keyboardIndex], &bounds);
    Serial.printf("[FAPP-KB2] Keyboard %u: actual=%d,%d..%d,%d hidden=%d\n",
      keyboardIndex, bounds.x1, bounds.y1, bounds.x2, bounds.y2,
      lv_obj_has_flag(scratch->pendingKeyboards[keyboardIndex], LV_OBJ_FLAG_HIDDEN));
  }

  return createdAny;
}

static bool renderAppTextContent(const LauncherAppEntry& app, const FAppManifest& manifest)
{
  lv_obj_add_flag(uic_AppContentArea, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(uic_AppContentArea, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(uic_AppContentArea, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_bg_color(uic_AppContentArea, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_bg_opa(uic_AppContentArea, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);

  lv_obj_t * contentLabel = lv_label_create(uic_AppContentArea);
  lv_obj_set_width(contentLabel, lv_pct(100));
  lv_label_set_long_mode(contentLabel, LV_LABEL_LONG_WRAP);
  lv_obj_align(contentLabel, LV_ALIGN_TOP_LEFT, 0, 0);
  lv_obj_set_style_text_font(contentLabel, &lv_font_montserrat_20, LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_text_color(contentLabel, lv_color_hex(getThemeContrastColor(0x000000)), LV_PART_MAIN | LV_STATE_DEFAULT);

  String contentPath = String(APPS_DIR) + "/" + app.folderName + "/" + manifest.content();
  String contentText;
  if (readTextFileLimited(contentPath, &contentText, 16000) && contentText.length() > 0) {
    lv_label_set_text(contentLabel, contentText.c_str());
    lv_obj_update_layout(uic_AppContentArea);
    return true;
  }

  contentText = "Keine Inhalte gefunden.\n\nLege eine Datei an:\n";
  contentText += contentPath;
  lv_label_set_text(contentLabel, contentText.c_str());
  lv_obj_update_layout(uic_AppContentArea);
  return false;
}

// fScript audio backend: platform service, not a built-in Radio application.
// This service also powers the Clock app's ./src/timer.mp3 alarm.
static void stopFAppAudio()
{
  if (gFAppAudioPlaying) audio.stopSong();
  gFAppAudioPlaying = false;
  gFAppAudioIsLocalFile = false;
}

static bool fappPlayAudioFile(const char * path)
{
  if (!gAudioReady || !sd_ok || path == NULL || path[0] == '\0' || !SD_MMC.exists(path) || OTARecovery_IsBusy()) {
    return false;
  }
  stopFAppAudio();
  if (!audio.connecttoFS(SD_MMC, path)) return false;
  gFAppAudioPlaying = true;
  gFAppAudioIsLocalFile = true;
  return true;
}

static bool fappControlAudio(FAppNativeFunction function, const FAppValue * arguments, uint8_t, FAppValue * result)
{
  switch (function) {
    case FAppNativeFunction::AudioStream: {
      if (!gAudioReady || WiFi.status() != WL_CONNECTED || OTARecovery_IsBusy()) {
        *result = FAppValue::boolean(false);
        return true;
      }
      stopFAppAudio();
      const bool started = audio.connecttohost(arguments[0].asString());
      if (started) {
        gFAppAudioPlaying = true;
        gFAppAudioIsLocalFile = false;
      }
      *result = FAppValue::boolean(started);
      return true;
    }
    case FAppNativeFunction::AudioStop:
      stopFAppAudio();
      *result = FAppValue::boolean(true);
      return true;
    case FAppNativeFunction::AudioSetVolume:
      audio.setVolume(static_cast<uint8_t>(arguments[0].asInteger()));
      *result = FAppValue::boolean(true);
      return true;
    case FAppNativeFunction::AudioVolume:
      *result = FAppValue::integer(audio.getVolume());
      return true;
    case FAppNativeFunction::AudioPlaying:
      if (gFAppAudioPlaying && !audio.isRunning()) stopFAppAudio();
      *result = FAppValue::boolean(gFAppAudioPlaying);
      return true;
    case FAppNativeFunction::AudioPosition:
      *result = FAppValue::integer(gFAppAudioPlaying && gFAppAudioIsLocalFile ? audio.getAudioCurrentTime() : 0);
      return true;
    case FAppNativeFunction::AudioDuration:
      *result = FAppValue::integer(gFAppAudioPlaying && gFAppAudioIsLocalFile ? audio.getAudioFileDuration() : 0);
      return true;
    case FAppNativeFunction::AudioSeek: {
      bool sought = false;
      if (gFAppAudioPlaying && gFAppAudioIsLocalFile) {
        sought = audio.setAudioPlayTime(static_cast<uint16_t>(arguments[0].asInteger()));
      }
      *result = FAppValue::boolean(sought);
      return true;
    }
    default:
      return false;
  }
}

static void fappRequestSystemRestart()
{
  gFAppRestartPending = true;
}

static bool fappStartTimer(uint32_t intervalMs)
{
  if (intervalMs < FAppHttpApi::kMinimumTimerIntervalMs ||
      intervalMs > FAppHttpApi::kMaximumTimerIntervalMs) return false;
  gFAppTimerIntervalMs = intervalMs;
  gFAppLastTimerMs = millis();
  return true;
}

void audioEvent(Audio::msg_t info)
{
  if (info.e != Audio::evt_eof) return;
  gFAppAudioPlaying = false;
  gFAppAudioIsLocalFile = false;
}

static String emailReadLine(WiFiClientSecure& client, unsigned long timeoutMs = 10000)
{
  String line;
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    while (client.available()) {
      char c = (char)client.read();
      if (c == '\r') continue;
      if (c == '\n') return line;
      line += c;
      if (line.length() > 512) return line;
    }
    if (!client.connected() && !client.available()) break;
    delay(2);
  }
  return line;
}

static bool emailReadExpectedPrefix(WiFiClientSecure& client, const char * prefix, String * answer = NULL)
{
  String line = emailReadLine(client);
  if (answer != NULL) *answer = line;
  if (prefix == NULL) return line.length() > 0;
  return line.startsWith(prefix);
}

static bool smtpExpectCode(WiFiClientSecure& client, int expectedCode, String * answer = NULL)
{
  bool gotExpected = false;
  String lastLine;
  unsigned long start = millis();
  do {
    lastLine = emailReadLine(client);
    if (lastLine.length() >= 3 && lastLine.substring(0, 3).toInt() == expectedCode) {
      gotExpected = true;
    }
    if (millis() - start > 15000) break;
  } while (lastLine.length() >= 4 && lastLine.charAt(3) == '-');

  if (answer != NULL) *answer = lastLine;
  return gotExpected;
}

static String emailBase64Encode(const String& input)
{
  static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  String out;
  int val = 0;
  int valb = -6;
  for (size_t i = 0; i < input.length(); i++) {
    val = (val << 8) + (uint8_t)input[i];
    valb += 8;
    while (valb >= 0) {
      out += table[(val >> valb) & 0x3F];
      valb -= 6;
    }
  }
  if (valb > -6) out += table[((val << 8) >> (valb + 8)) & 0x3F];
  while (out.length() % 4) out += '=';
  return out;
}

static int emailBase64Value(char c)
{
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

static String emailBase64Decode(const String& input)
{
  String out;
  int val = 0;
  int valb = -8;
  for (size_t i = 0; i < input.length(); i++) {
    char c = input[i];
    if (c == '=') break;
    int d = emailBase64Value(c);
    if (d < 0) continue;
    val = (val << 6) + d;
    valb += 6;
    if (valb >= 0) {
      out += (char)((val >> valb) & 0xFF);
      valb -= 8;
    }
  }
  return out;
}

static String emailDecodeQuotedPrintableWord(const String& input)
{
  String out;
  for (size_t i = 0; i < input.length(); i++) {
    char c = input[i];
    if (c == '_') {
      out += ' ';
    } else if (c == '=' && i + 2 < input.length()) {
      char h1 = input[i + 1];
      char h2 = input[i + 2];
      if (isxdigit(h1) && isxdigit(h2)) {
        char hex[3] = { h1, h2, 0 };
        out += (char)strtol(hex, NULL, 16);
        i += 2;
      } else {
        out += c;
      }
    } else {
      out += c;
    }
  }
  return out;
}

static String emailDecodeMimeHeader(const String& input)
{
  String out;
  int pos = 0;
  while (pos < (int)input.length()) {
    int start = input.indexOf("=?", pos);
    if (start < 0) {
      out += input.substring(pos);
      break;
    }
    out += input.substring(pos, start);
    int q1 = input.indexOf('?', start + 2);
    int q2 = input.indexOf('?', q1 + 1);
    int end = input.indexOf("?=", q2 + 1);
    if (q1 < 0 || q2 < 0 || end < 0) {
      out += input.substring(start);
      break;
    }
    String encoding = input.substring(q1 + 1, q2);
    String payload = input.substring(q2 + 1, end);
    encoding.toUpperCase();
    if (encoding == "B") {
      out += emailBase64Decode(payload);
    } else if (encoding == "Q") {
      out += emailDecodeQuotedPrintableWord(payload);
    } else {
      out += payload;
    }
    pos = end + 2;
    while (pos < (int)input.length() && input[pos] == ' ') pos++;
  }
  out.trim();
  return out;
}

static String emailSanitizeFileName(const String& value)
{
  String out;
  for (size_t i = 0; i < value.length(); i++) {
    char c = value[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_') {
      out += c;
    } else {
      out += '_';
    }
    if (out.length() >= 80) break;
  }
  if (out.length() == 0) out = String(millis());
  return out;
}

static String emailTrimForRoller(String value, int maxLen)
{
  value.replace("\r", " ");
  value.replace("\n", " ");
  value.trim();
  if ((int)value.length() > maxLen) {
    value = value.substring(0, maxLen - 3) + "...";
  }
  return value;
}

static void resetEmailAppState()
{
  gEmailUiVisible = false;
  gEmailFetchRunning = false;
  gEmailMessageCount = 0;
  gOutgoingEmailMessageCount = 0;
  if (ui_Email != NULL) {
    ui_Email_screen_destroy();
  }
}

static bool ensureEmailDirectories()
{
  if (!sd_ok) return false;

  if (!SD_MMC.exists("/system")) SD_MMC.mkdir("/system");
  if (!SD_MMC.exists(EMAIL_SYSTEM_DIR)) SD_MMC.mkdir(EMAIL_SYSTEM_DIR);
  if (!SD_MMC.exists(EMAIL_DIR)) SD_MMC.mkdir(EMAIL_DIR);
  if (!SD_MMC.exists(EMAIL_INBOX_DIR)) SD_MMC.mkdir(EMAIL_INBOX_DIR);
  if (!SD_MMC.exists(EMAIL_OUTGOING_DIR)) SD_MMC.mkdir(EMAIL_OUTGOING_DIR);

  return SD_MMC.exists(EMAIL_INBOX_DIR) && SD_MMC.exists(EMAIL_OUTGOING_DIR);
}

static bool emailParseBool(String value, bool defaultValue)
{
  value.trim();
  value.toLowerCase();
  if (value == "1" || value == "true" || value == "yes" || value == "on") return true;
  if (value == "0" || value == "false" || value == "no" || value == "off") return false;
  return defaultValue;
}

static void emailParseServerValue(String value, String * host, uint16_t * port, bool * ssl, bool * startTls)
{
  value.trim();
  if (value.length() == 0) return;

  String lower = value;
  lower.toLowerCase();
  if (lower.startsWith("smtps://") || lower.startsWith("imaps://") || lower.startsWith("pop3s://") || lower.startsWith("ssl://")) {
    int schemeEnd = value.indexOf("://");
    value = value.substring(schemeEnd + 3);
    if (ssl != NULL) *ssl = true;
    if (startTls != NULL) *startTls = false;
  } else if (lower.startsWith("smtp://") || lower.startsWith("imap://") || lower.startsWith("pop3://")) {
    int schemeEnd = value.indexOf("://");
    value = value.substring(schemeEnd + 3);
  } else if (lower.startsWith("starttls://") || lower.startsWith("tls://")) {
    int schemeEnd = value.indexOf("://");
    value = value.substring(schemeEnd + 3);
    if (ssl != NULL) *ssl = false;
    if (startTls != NULL) *startTls = true;
  }

  int slash = value.indexOf('/');
  if (slash >= 0) value = value.substring(0, slash);
  value.trim();

  int colon = value.lastIndexOf(':');
  if (colon > 0 && value.indexOf(':') == colon) {
    String portText = value.substring(colon + 1);
    portText.trim();
    int parsedPort = portText.toInt();
    if (parsedPort > 0 && parsedPort <= 65535) {
      value = value.substring(0, colon);
      value.trim();
      if (port != NULL) *port = (uint16_t)parsedPort;
    }
  }

  if (host != NULL) *host = value;
}

static int emailKeyValueSeparator(const String& line)
{
  const int equals = line.indexOf('=');
  const int colon = line.indexOf(':');
  int separator = -1;

  if (equals > 0) separator = equals;
  if (colon > 0 && (separator < 0 || colon < separator)) separator = colon;

  // In the legacy one-line format, ':' can occur later in a server URL or
  // host:port value. Only accept a key/value separator before the first '|'.
  const int pipe = line.indexOf('|');
  if (pipe >= 0 && (separator < 0 || pipe < separator)) return -1;
  return separator;
}

static void applyEmailLoginKeyValue(EmailLoginConfig * cfg, String key, String value)
{
  if (cfg == NULL) return;
  key.trim();
  value.trim();
  key.toLowerCase();

  if (key == "protocol" || key == "incoming_protocol") {
    value.toLowerCase();
    cfg->protocol = value;
  } else if (key == "email" || key == "address" || key == "mail") cfg->email = value;
  else if (key == "from_email" || key == "sender_email" || key == "from") cfg->fromEmail = value;
  else if (key == "reply_to" || key == "replyto") cfg->replyTo = value;
  else if (key == "user" || key == "username" || key == "login") cfg->user = value;
  else if (key == "password" || key == "pass") {
    String decrypted;
    if (decodeStoredCredential(value, &decrypted)) cfg->password = decrypted;
    else Serial.println("[SECURITY] E-Mail-Passwort kann auf diesem Gerät nicht entschlüsselt werden.");
    SecureCredentials::clear(&decrypted);
  }
  else if (key == "incoming_server") {
    emailParseServerValue(value, &cfg->pop3Server, &cfg->pop3Port, &cfg->pop3Ssl, NULL);
    emailParseServerValue(value, &cfg->imapServer, &cfg->imapPort, &cfg->imapSsl, NULL);
  }
  else if (key == "pop3_server" || key == "pop_server") emailParseServerValue(value, &cfg->pop3Server, &cfg->pop3Port, &cfg->pop3Ssl, NULL);
  else if (key == "imap_server" || key == "imap_host") emailParseServerValue(value, &cfg->imapServer, &cfg->imapPort, &cfg->imapSsl, NULL);
  else if (key == "incoming_port") {
    cfg->pop3Port = value.toInt();
    cfg->imapPort = value.toInt();
  }
  else if (key == "pop3_port" || key == "pop_port") cfg->pop3Port = value.toInt();
  else if (key == "imap_port") cfg->imapPort = value.toInt();
  else if (key == "imap_folder" || key == "imap_mailbox" || key == "mailbox") cfg->imapFolder = value;
  else if (key == "smtp_server" || key == "outgoing_server") emailParseServerValue(value, &cfg->smtpServer, &cfg->smtpPort, &cfg->smtpSsl, &cfg->smtpStartTls);
  else if (key == "smtp_port" || key == "outgoing_port") cfg->smtpPort = value.toInt();
  else if (key == "name" || key == "sender_name") cfg->senderName = value;
  else if (key == "pop3_ssl") {
    cfg->pop3Ssl = emailParseBool(value, true);
  } else if (key == "imap_ssl") {
    cfg->imapSsl = emailParseBool(value, true);
  } else if (key == "smtp_ssl") {
    cfg->smtpSsl = emailParseBool(value, true);
  } else if (key == "smtp_starttls" || key == "smtp_tls" || key == "starttls") {
    cfg->smtpStartTls = emailParseBool(value, false);
    if (cfg->smtpStartTls) cfg->smtpSsl = false;
  } else if (key == "allow_technical_sender") {
    cfg->allowTechnicalSender = emailParseBool(value, false);
  }
}

static bool migrateEmailPasswordIfNeeded()
{
  recoverCredentialFileIfNeeded(EMAIL_LOGIN_FILE, EMAIL_LOGIN_BACKUP);
  if (!sd_ok || !SD_MMC.exists(EMAIL_LOGIN_FILE)) return false;

  bool needsMigration = false;
  File inspection = SD_MMC.open(EMAIL_LOGIN_FILE, FILE_READ);
  if (!inspection) return false;
  while (inspection.available() && !needsMigration) {
    String line = inspection.readStringUntil('\n');
    line.replace("\r", "");
    line.trim();
    if (line.length() == 0 || line.startsWith("#")) continue;

    int separator = emailKeyValueSeparator(line);
    if (separator > 0) {
      String key = line.substring(0, separator);
      key.trim();
      key.toLowerCase();
      if (key == "password" || key == "pass") {
        String value = line.substring(separator + 1);
        value.trim();
        needsMigration = value.length() > 0 && !SecureCredentials::isEncrypted(value);
        SecureCredentials::clear(&value);
      }
    } else {
      int first = line.indexOf('|');
      int second = first < 0 ? -1 : line.indexOf('|', first + 1);
      int third = second < 0 ? -1 : line.indexOf('|', second + 1);
      if (second >= 0 && third > second) {
        String value = line.substring(second + 1, third);
        value.trim();
        needsMigration = value.length() > 0 && !SecureCredentials::isEncrypted(value);
        SecureCredentials::clear(&value);
      }
    }
  }
  inspection.close();
  if (!needsMigration) return true;

  File source = SD_MMC.open(EMAIL_LOGIN_FILE, FILE_READ);
  if (!source) return false;
  if (SD_MMC.exists(EMAIL_LOGIN_TEMP)) SD_MMC.remove(EMAIL_LOGIN_TEMP);
  File target = SD_MMC.open(EMAIL_LOGIN_TEMP, FILE_WRITE);
  if (!target) {
    source.close();
    return false;
  }

  bool migrationNeeded = false;
  bool migrationFailed = false;
  while (source.available()) {
    String originalLine = source.readStringUntil('\n');
    originalLine.replace("\r", "");
    String line = originalLine;
    line.trim();

    bool handled = false;
    if (line.length() > 0 && !line.startsWith("#")) {
      int separator = emailKeyValueSeparator(line);
      if (separator > 0) {
        String key = line.substring(0, separator);
        key.trim();
        key.toLowerCase();
        if (key == "password" || key == "pass") {
          String storedPassword = line.substring(separator + 1);
          storedPassword.trim();
          if (storedPassword.length() > 0 && !SecureCredentials::isEncrypted(storedPassword)) {
            String encryptedPassword;
            if (SecureCredentials::encrypt(storedPassword, &encryptedPassword)) {
              int originalSeparator = emailKeyValueSeparator(originalLine);
              target.print(originalLine.substring(0, originalSeparator + 1));
              target.println(encryptedPassword);
              migrationNeeded = true;
              handled = true;
            } else {
              migrationFailed = true;
            }
            SecureCredentials::clear(&encryptedPassword);
            SecureCredentials::clear(&storedPassword);
          }
        }
      } else {
        // Legacy one-line format: email|user|password|incoming|port|smtp|port
        int first = line.indexOf('|');
        int second = first < 0 ? -1 : line.indexOf('|', first + 1);
        int third = second < 0 ? -1 : line.indexOf('|', second + 1);
        if (second >= 0 && third > second) {
          String storedPassword = line.substring(second + 1, third);
          storedPassword.trim();
          if (storedPassword.length() > 0 && !SecureCredentials::isEncrypted(storedPassword)) {
            String encryptedPassword;
            if (SecureCredentials::encrypt(storedPassword, &encryptedPassword)) {
              target.print(line.substring(0, second + 1));
              target.print(encryptedPassword);
              target.println(line.substring(third));
              migrationNeeded = true;
              handled = true;
            } else {
              migrationFailed = true;
            }
            SecureCredentials::clear(&encryptedPassword);
            SecureCredentials::clear(&storedPassword);
          }
        }
      }
    }

    if (!handled) target.println(originalLine);
  }

  target.flush();
  target.close();
  source.close();

  if (!migrationNeeded || migrationFailed) {
    SD_MMC.remove(EMAIL_LOGIN_TEMP);
    if (migrationFailed) Serial.println("[SECURITY] Klartext-E-Mail-Passwort konnte nicht migriert werden.");
    return !migrationFailed;
  }

  const bool installed = installMigratedCredentialFile(EMAIL_LOGIN_FILE, EMAIL_LOGIN_TEMP, EMAIL_LOGIN_BACKUP);
  Serial.println(installed
    ? "[SECURITY] E-Mail-Passwort auf der SD-Karte verschlüsselt."
    : "[SECURITY] Migration des E-Mail-Passworts konnte nicht abgeschlossen werden.");
  return installed;
}

static bool loadEmailLoginConfig(EmailLoginConfig * cfg)
{
  if (cfg == NULL) return false;
  cfg->protocol = "pop3";
  cfg->email = "";
  cfg->user = "";
  cfg->password = "";
  cfg->pop3Server = "";
  cfg->imapServer = "";
  cfg->smtpServer = "";
  cfg->fromEmail = "";
  cfg->replyTo = "";
  cfg->senderName = "fOS";
  cfg->imapFolder = "INBOX";
  cfg->pop3Port = 995;
  cfg->imapPort = 993;
  cfg->smtpPort = 465;
  cfg->pop3Ssl = true;
  cfg->imapSsl = true;
  cfg->smtpSsl = true;
  cfg->smtpStartTls = false;
  cfg->allowTechnicalSender = false;

  if (!sd_ok) return false;
  if (!migrateEmailPasswordIfNeeded()) {
    Serial.println("[SECURITY] E-Mail-Konfiguration wird wegen fehlgeschlagener Passwortmigration nicht verwendet.");
    return false;
  }
  if (!SD_MMC.exists(EMAIL_LOGIN_FILE)) return false;
  File f = SD_MMC.open(EMAIL_LOGIN_FILE, FILE_READ);
  if (!f) return false;

  bool foundKeyValue = false;
  String flatLine = "";
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    if (line.length() == 0 || line.startsWith("#")) continue;
    int sep = emailKeyValueSeparator(line);
    if (sep > 0) {
      foundKeyValue = true;
      applyEmailLoginKeyValue(cfg, line.substring(0, sep), line.substring(sep + 1));
    } else {
      if (flatLine.length() > 0) flatLine += "|";
      flatLine += line;
    }
  }
  f.close();

  if (!foundKeyValue && flatLine.length() > 0) {
    String parts[7];
    int count = 0;
    int start = 0;
    while (count < 7) {
      int sep = flatLine.indexOf('|', start);
      if (sep < 0) sep = flatLine.length();
      parts[count++] = flatLine.substring(start, sep);
      if (sep >= (int)flatLine.length()) break;
      start = sep + 1;
    }
    if (count >= 6) {
      cfg->email = parts[0];
      cfg->user = parts[1];
      String decrypted;
      if (decodeStoredCredential(parts[2], &decrypted)) cfg->password = decrypted;
      else Serial.println("[SECURITY] E-Mail-Passwort kann auf diesem Gerät nicht entschlüsselt werden.");
      SecureCredentials::clear(&decrypted);
      emailParseServerValue(parts[3], &cfg->pop3Server, &cfg->pop3Port, &cfg->pop3Ssl, NULL);
      emailParseServerValue(parts[3], &cfg->imapServer, &cfg->imapPort, &cfg->imapSsl, NULL);
      cfg->pop3Port = parts[4].toInt();
      cfg->imapPort = parts[4].toInt();
      emailParseServerValue(parts[5], &cfg->smtpServer, &cfg->smtpPort, &cfg->smtpSsl, &cfg->smtpStartTls);
      if (count >= 7) cfg->smtpPort = parts[6].toInt();
    }
  }

  if (cfg->user.length() == 0) cfg->user = cfg->email;
  if (cfg->pop3Port == 0) cfg->pop3Port = 995;
  if (cfg->imapPort == 0) cfg->imapPort = 993;
  if (cfg->smtpPort == 0) cfg->smtpPort = 465;
  if (cfg->smtpPort == 587) {
    cfg->smtpStartTls = true;
    cfg->smtpSsl = false;
  } else if (cfg->smtpPort == 465 && !cfg->smtpStartTls) {
    cfg->smtpSsl = true;
  }
  cfg->protocol.toLowerCase();
  if (cfg->protocol != "imap") cfg->protocol = "pop3";
  if (cfg->imapServer.length() == 0 && cfg->protocol == "imap") cfg->imapServer = cfg->pop3Server;
  if (cfg->pop3Server.length() == 0 && cfg->protocol == "pop3") cfg->pop3Server = cfg->imapServer;
  if (cfg->imapFolder.length() == 0) cfg->imapFolder = "INBOX";

  bool incomingOk = (cfg->protocol == "imap")
    ? (cfg->imapServer.length() > 0)
    : (cfg->pop3Server.length() > 0);

  return cfg->email.length() > 0 &&
         cfg->user.length() > 0 &&
         cfg->password.length() > 0 &&
         incomingOk &&
         cfg->smtpServer.length() > 0;
}

static bool parseCachedEmailFile(const String& path, EmailMessageEntry * msg)
{
  if (msg == NULL) return false;
  File f = SD_MMC.open(path.c_str(), FILE_READ);
  if (!f) return false;

  msg->uid = "";
  msg->filePath = path;
  msg->from = "";
  msg->to = "";
  msg->subject = "";
  msg->date = "";
  msg->status = "";
  msg->body = "";
  bool inBody = false;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.replace("\r", "");
    if (inBody) {
      if (msg->body.length() < EMAIL_MAX_BODY_CHARS) {
        msg->body += line;
        msg->body += "\n";
      }
      continue;
    }
    if (line == "body:") {
      inBody = true;
      continue;
    }
    int sep = line.indexOf(':');
    if (sep <= 0) continue;
    String key = line.substring(0, sep);
    String value = line.substring(sep + 1);
    key.trim();
    value.trim();
    if (key == "uid") msg->uid = value;
    else if (key == "from") msg->from = value;
    else if (key == "to") msg->to = value;
    else if (key == "subject") msg->subject = value;
    else if (key == "date") msg->date = value;
    else if (key == "status") msg->status = value;
  }
  f.close();

  if (msg->from.length() == 0 && msg->to.length() > 0) msg->from = "To: " + msg->to;
  if (msg->from.length() == 0) msg->from = "(unknown)";
  if (msg->subject.length() == 0) msg->subject = "(no subject)";
  return true;
}

static int emailMonthNumber(const char * monthText)
{
  if (monthText == NULL) return 0;
  static const char * const months[] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
  };
  String month(monthText);
  for (int i = 0; i < 12; i++) {
    if (month.equalsIgnoreCase(months[i])) return i + 1;
  }
  return 0;
}

static int64_t emailDaysFromCivil(int year, unsigned month, unsigned day)
{
  year -= month <= 2;
  const int era = (year >= 0 ? year : year - 399) / 400;
  const unsigned yearOfEra = (unsigned)(year - era * 400);
  const unsigned adjustedMonth = month > 2 ? month - 3 : month + 9;
  const unsigned dayOfYear = (153 * adjustedMonth + 2) / 5 + day - 1;
  const unsigned dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
  return (int64_t)era * 146097 + (int64_t)dayOfEra - 719468;
}

static int emailTimeZoneOffsetMinutes(const char * zoneText)
{
  if (zoneText == NULL || zoneText[0] == '\0') return 0;

  String zone(zoneText);
  zone.trim();
  zone.toUpperCase();
  if (zone == "UT" || zone == "UTC" || zone == "GMT") return 0;
  if (zone == "EST") return -5 * 60;
  if (zone == "EDT") return -4 * 60;
  if (zone == "CST") return -6 * 60;
  if (zone == "CDT") return -5 * 60;
  if (zone == "MST") return -7 * 60;
  if (zone == "MDT") return -6 * 60;
  if (zone == "PST") return -8 * 60;
  if (zone == "PDT") return -7 * 60;

  if (zone[0] != '+' && zone[0] != '-') return 0;
  String digits = zone.substring(1);
  digits.replace(":", "");
  if (digits.length() < 4) return 0;
  for (int i = 0; i < 4; i++) {
    if (!isdigit((unsigned char)digits[i])) return 0;
  }
  int hours = digits.substring(0, 2).toInt();
  int minutes = digits.substring(2, 4).toInt();
  if (hours > 23 || minutes > 59) return 0;
  int offset = hours * 60 + minutes;
  return zone[0] == '-' ? -offset : offset;
}

static int64_t emailDateSortKey(String date)
{
  date.trim();
  int comma = date.indexOf(',');
  if (comma >= 0) {
    date = date.substring(comma + 1);
    date.trim();
  }

  int day = 0;
  int year = 0;
  int hour = 0;
  int minute = 0;
  int second = 0;
  char monthText[4] = { 0 };
  char zoneText[8] = { 0 };

  int fields = sscanf(
    date.c_str(),
    "%d %3s %d %d:%d:%d %7s",
    &day, monthText, &year, &hour, &minute, &second, zoneText
  );
  if (fields < 6) {
    second = 0;
    zoneText[0] = '\0';
    fields = sscanf(
      date.c_str(),
      "%d %3s %d %d:%d %7s",
      &day, monthText, &year, &hour, &minute, zoneText
    );
    if (fields < 5) return 0;
  }

  if (year < 100) year += year >= 70 ? 1900 : 2000;
  int month = emailMonthNumber(monthText);
  if (year < 1970 || month < 1 || day < 1 || day > 31 ||
      hour < 0 || hour > 23 || minute < 0 || minute > 59 ||
      second < 0 || second > 60) {
    return 0;
  }

  int64_t timestamp = emailDaysFromCivil(year, (unsigned)month, (unsigned)day) * 86400LL;
  timestamp += (int64_t)hour * 3600LL + (int64_t)minute * 60LL + second;
  timestamp -= (int64_t)emailTimeZoneOffsetMinutes(zoneText) * 60LL;
  return timestamp;
}

static uint64_t emailNumericFallbackKey(const EmailMessageEntry& msg)
{
  String value = msg.uid.length() > 0 ? msg.uid : msg.filePath;
  int end = (int)value.length() - 1;
  while (end >= 0 && !isdigit((unsigned char)value[end])) end--;
  if (end < 0) return 0;
  int start = end;
  while (start > 0 && isdigit((unsigned char)value[start - 1])) start--;
  return strtoull(value.substring(start, end + 1).c_str(), NULL, 10);
}

static bool emailMessageIsNewer(const EmailMessageEntry& left, const EmailMessageEntry& right)
{
  int64_t leftDate = emailDateSortKey(left.date);
  int64_t rightDate = emailDateSortKey(right.date);
  if (leftDate != rightDate) return leftDate > rightDate;

  uint64_t leftFallback = emailNumericFallbackKey(left);
  uint64_t rightFallback = emailNumericFallbackKey(right);
  if (leftFallback != rightFallback) return leftFallback > rightFallback;
  return left.filePath.compareTo(right.filePath) > 0;
}

static void sortEmailMessagesNewestFirst(EmailMessageEntry * messages, uint8_t count)
{
  if (messages == NULL || count < 2) return;
  for (uint8_t i = 1; i < count; i++) {
    EmailMessageEntry current = messages[i];
    uint8_t insertAt = i;
    while (insertAt > 0 && emailMessageIsNewer(current, messages[insertAt - 1])) {
      messages[insertAt] = messages[insertAt - 1];
      insertAt--;
    }
    messages[insertAt] = current;
  }
}

static void loadEmailMessagesFromDir(const char * directoryPath, EmailMessageEntry * messages, uint8_t * count)
{
  if (messages == NULL || count == NULL) return;
  *count = 0;
  if (!ensureEmailDirectories()) return;

  File dir = SD_MMC.open(directoryPath);
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    return;
  }

  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory()) {
      String path = String(directoryPath) + "/" + pathBasename(String(entry.name()));
      EmailMessageEntry msg;
      if (parseCachedEmailFile(path, &msg)) {
        if (*count < MAX_EMAIL_MESSAGES) {
          messages[(*count)++] = msg;
        } else {
          uint8_t oldestIndex = 0;
          for (uint8_t i = 1; i < *count; i++) {
            if (emailMessageIsNewer(messages[oldestIndex], messages[i])) {
              oldestIndex = i;
            }
          }
          if (emailMessageIsNewer(msg, messages[oldestIndex])) {
            messages[oldestIndex] = msg;
          }
        }
      }
    }
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();
  sortEmailMessagesNewestFirst(messages, *count);
}

static void loadCachedEmails()
{
  loadEmailMessagesFromDir(EMAIL_INBOX_DIR, gEmailMessages, &gEmailMessageCount);
}

static void loadCachedOutgoingEmails()
{
  loadEmailMessagesFromDir(EMAIL_OUTGOING_DIR, gOutgoingEmailMessages, &gOutgoingEmailMessageCount);
}

static void fillEmailRoller(lv_obj_t * roller, EmailMessageEntry * messages, uint8_t messageCount, const char * emptyText, bool outgoing)
{
  if (roller == NULL) return;

  String options;
  if (!sd_ok) {
    options = "SD card missing";
  } else if (messageCount == 0) {
    options = emptyText;
  } else {
    for (uint8_t i = 0; i < messageCount; i++) {
      String date = emailTrimForRoller(messages[i].date, 16);
      String address = outgoing && messages[i].to.length() > 0 ? messages[i].to : messages[i].from;
      String from = emailTrimForRoller(address, 30);
      String subject = emailTrimForRoller(messages[i].subject, 46);
      if (date.length() == 0) date = "--";
      if (outgoing && messages[i].status.length() > 0) {
        options += date + " | " + messages[i].status + " | " + from + " | " + subject;
      } else {
        options += date + " | " + from + " | " + subject;
      }
      if (i + 1 < messageCount) options += "\n";
    }
  }

  lv_roller_set_options(roller, options.c_str(), LV_ROLLER_MODE_NORMAL);
  lv_roller_set_selected(roller, 0, LV_ANIM_OFF);
}

static void fillEmailRollers()
{
  fillEmailRoller(uic_EmailRollerInbox, gEmailMessages, gEmailMessageCount, "No cached emails", false);
  fillEmailRoller(uic_EmailRollerOutgoing, gOutgoingEmailMessages, gOutgoingEmailMessageCount, "No outgoing emails", true);
}

static void emailApplyHeaderLine(EmailMessageEntry * msg, const String& headerLine)
{
  if (msg == NULL) return;
  int sep = headerLine.indexOf(':');
  if (sep <= 0) return;

  String key = headerLine.substring(0, sep);
  String value = headerLine.substring(sep + 1);
  key.trim();
  key.toLowerCase();
  value.trim();
  value = emailDecodeMimeHeader(value);

  if (key == "from") msg->from = value;
  else if (key == "subject") msg->subject = value;
  else if (key == "date") msg->date = value;
}

static int emailFindHeaderBodySplit(const String& raw)
{
  int split = raw.indexOf("\n\n");
  return split < 0 ? -1 : split;
}

static String emailHeaderValue(const String& headers, const String& wantedKey)
{
  String folded;
  String current;
  int start = 0;
  while (start <= (int)headers.length()) {
    int end = headers.indexOf('\n', start);
    if (end < 0) end = headers.length();
    String line = headers.substring(start, end);
    line.replace("\r", "");

    if (line.length() > 0 && (line[0] == ' ' || line[0] == '\t')) {
      current += " ";
      current += line;
    } else {
      if (current.length() > 0) {
        if (folded.length() > 0) folded += "\n";
        folded += current;
      }
      current = line;
    }

    if (end >= (int)headers.length()) break;
    start = end + 1;
  }
  if (current.length() > 0) {
    if (folded.length() > 0) folded += "\n";
    folded += current;
  }

  String wanted = wantedKey;
  wanted.toLowerCase();
  start = 0;
  while (start <= (int)folded.length()) {
    int end = folded.indexOf('\n', start);
    if (end < 0) end = folded.length();
    String line = folded.substring(start, end);
    int sep = line.indexOf(':');
    if (sep > 0) {
      String key = line.substring(0, sep);
      key.trim();
      key.toLowerCase();
      if (key == wanted) {
        String value = line.substring(sep + 1);
        value.trim();
        return value;
      }
    }
    if (end >= (int)folded.length()) break;
    start = end + 1;
  }
  return "";
}

static String emailDecodeQuotedPrintableBody(const String& input)
{
  String out;
  for (size_t i = 0; i < input.length(); i++) {
    char c = input[i];
    if (c == '=' && i + 1 < input.length()) {
      char n1 = input[i + 1];
      if (n1 == '\n') {
        i += 1;
        continue;
      }
      if (n1 == '\r' && i + 2 < input.length() && input[i + 2] == '\n') {
        i += 2;
        continue;
      }
      if (i + 2 < input.length() && isxdigit((unsigned char)n1) && isxdigit((unsigned char)input[i + 2])) {
        char hex[3] = { n1, input[i + 2], 0 };
        out += (char)strtol(hex, NULL, 16);
        i += 2;
        continue;
      }
    }
    if (c != '\r') out += c;
  }
  return out;
}

static String emailDecodeTransferBody(String body, String encoding)
{
  encoding.trim();
  encoding.toLowerCase();
  if (encoding == "base64") {
    return emailBase64Decode(body);
  }
  if (encoding == "quoted-printable") {
    return emailDecodeQuotedPrintableBody(body);
  }
  body.replace("\r", "");
  return body;
}

static String emailDecodeHtmlEntity(const String& entity)
{
  if (entity == "amp") return "&";
  if (entity == "lt") return "<";
  if (entity == "gt") return ">";
  if (entity == "quot") return "\"";
  if (entity == "apos") return "'";
  if (entity == "nbsp") return " ";
  if (entity.startsWith("#x") || entity.startsWith("#X")) {
    long value = strtol(entity.substring(2).c_str(), NULL, 16);
    if (value > 0 && value < 128) {
      String out;
      out += (char)value;
      return out;
    }
  } else if (entity.startsWith("#")) {
    long value = strtol(entity.substring(1).c_str(), NULL, 10);
    if (value > 0 && value < 128) {
      String out;
      out += (char)value;
      return out;
    }
  }
  return "&" + entity + ";";
}

static String emailHtmlToText(const String& html)
{
  String out;
  bool inTag = false;
  bool lastWasSpace = false;
  for (size_t i = 0; i < html.length(); i++) {
    char c = html[i];
    if (c == '<') {
      String tag;
      size_t j = i + 1;
      while (j < html.length() && j < i + 14 && html[j] != '>' && !isspace((unsigned char)html[j])) {
        tag += html[j++];
      }
      tag.toLowerCase();
      if (tag == "br" || tag == "br/" || tag == "p" || tag == "/p" || tag == "div" || tag == "/div" || tag == "li" || tag == "/li") {
        if (out.length() > 0 && out[out.length() - 1] != '\n') out += "\n";
        lastWasSpace = false;
      }
      inTag = true;
      continue;
    }
    if (inTag) {
      if (c == '>') inTag = false;
      continue;
    }
    if (c == '&') {
      int semi = html.indexOf(';', i + 1);
      if (semi > (int)i && semi - (int)i <= 10) {
        out += emailDecodeHtmlEntity(html.substring(i + 1, semi));
        i = semi;
        lastWasSpace = false;
        continue;
      }
    }
    if (c == '\r') continue;
    if (c == '\n' || c == '\t' || c == ' ') {
      if (!lastWasSpace) {
        out += (c == '\n') ? '\n' : ' ';
        lastWasSpace = true;
      }
    } else {
      out += c;
      lastWasSpace = false;
    }
  }
  out.trim();
  return out;
}

static String emailBoundaryFromContentType(String contentType)
{
  String lower = contentType;
  lower.toLowerCase();
  int pos = lower.indexOf("boundary=");
  if (pos < 0) return "";
  pos += 9;
  while (pos < (int)contentType.length() && contentType[pos] == ' ') pos++;

  String boundary;
  if (pos < (int)contentType.length() && contentType[pos] == '"') {
    pos++;
    int end = contentType.indexOf('"', pos);
    if (end < 0) end = contentType.length();
    boundary = contentType.substring(pos, end);
  } else {
    int end = pos;
    while (end < (int)contentType.length() && contentType[end] != ';' && contentType[end] != '\r' && contentType[end] != '\n') end++;
    boundary = contentType.substring(pos, end);
  }
  boundary.trim();
  return boundary;
}

static String emailNormalizeDisplayBody(String body)
{
  body.replace("\r", "");
  body.replace("\t", " ");
  while (body.indexOf("\n\n\n") >= 0) body.replace("\n\n\n", "\n\n");
  body.trim();
  if (body.length() > EMAIL_MAX_BODY_CHARS) {
    body = body.substring(0, EMAIL_MAX_BODY_CHARS - 16);
    body += "\n...(truncated)";
  }
  return body;
}

static void emailExtractMimeText(const String& headers, const String& content, String * plain, String * html)
{
  String contentType = emailHeaderValue(headers, "Content-Type");
  String transferEncoding = emailHeaderValue(headers, "Content-Transfer-Encoding");
  String disposition = emailHeaderValue(headers, "Content-Disposition");
  String lowerType = contentType;
  String lowerDisposition = disposition;
  lowerType.toLowerCase();
  lowerDisposition.toLowerCase();

  if (lowerDisposition.startsWith("attachment")) return;

  if (lowerType.indexOf("multipart/") >= 0) {
    String boundary = emailBoundaryFromContentType(contentType);
    if (boundary.length() == 0) return;
    String marker = "--" + boundary;
    int markerPos = content.indexOf(marker);
    while (markerPos >= 0) {
      int lineEnd = content.indexOf('\n', markerPos);
      if (lineEnd < 0) break;
      String markerLine = content.substring(markerPos, lineEnd);
      markerLine.trim();
      if (markerLine.endsWith("--")) break;

      int partStart = lineEnd + 1;
      int nextMarker = content.indexOf("\n" + marker, partStart);
      int partEnd = nextMarker >= 0 ? nextMarker : content.length();
      String part = content.substring(partStart, partEnd);
      int split = emailFindHeaderBodySplit(part);
      if (split >= 0) {
        String partHeaders = part.substring(0, split);
        String partBody = part.substring(split + 2);
        emailExtractMimeText(partHeaders, partBody, plain, html);
      }
      if (plain != NULL && plain->length() > 0) return;
      if (nextMarker < 0) break;
      markerPos = nextMarker + 1;
    }
    return;
  }

  String decoded = emailDecodeTransferBody(content, transferEncoding);
  if (lowerType.indexOf("text/html") >= 0) {
    if (html != NULL && html->length() == 0) *html = emailHtmlToText(decoded);
  } else if (lowerType.indexOf("text/plain") >= 0 || lowerType.length() == 0) {
    if (plain != NULL && plain->length() == 0) *plain = decoded;
  }
}

static String emailExtractReadableBody(const String& headers, const String& rawBody)
{
  String plain;
  String html;
  emailExtractMimeText(headers, rawBody, &plain, &html);
  if (plain.length() > 0) return emailNormalizeDisplayBody(plain);
  if (html.length() > 0) return emailNormalizeDisplayBody(html);

  String fallback = emailDecodeTransferBody(rawBody, emailHeaderValue(headers, "Content-Transfer-Encoding"));
  return emailNormalizeDisplayBody(fallback);
}

static EmailMessageEntry emailParseRawMessage(const String& uid, const String& raw)
{
  EmailMessageEntry msg;
  msg.uid = uid;
  msg.filePath = "";
  msg.from = "(unknown)";
  msg.to = "";
  msg.subject = "(no subject)";
  msg.date = "";
  msg.status = "";
  msg.body = "";

  bool inHeaders = true;
  String headerLine = "";
  String headerBlock = "";
  String rawBody = "";
  int start = 0;
  while (start <= (int)raw.length()) {
    int end = raw.indexOf('\n', start);
    if (end < 0) end = raw.length();
    String line = raw.substring(start, end);
    line.replace("\r", "");

    if (inHeaders) {
      if (line.length() == 0) {
        if (headerLine.length() > 0) emailApplyHeaderLine(&msg, headerLine);
        headerLine = "";
        inHeaders = false;
      } else if (line[0] == ' ' || line[0] == '\t') {
        headerLine += " ";
        headerLine += line;
      } else {
        if (headerLine.length() > 0) emailApplyHeaderLine(&msg, headerLine);
        headerLine = line;
      }
      if (inHeaders && line.length() > 0) {
        headerBlock += line;
        headerBlock += "\n";
      }
    } else if (rawBody.length() < EMAIL_MAX_RAW_CHARS) {
      rawBody += line;
      rawBody += "\n";
    }

    if (end >= (int)raw.length()) break;
    start = end + 1;
  }

  msg.body = emailExtractReadableBody(headerBlock, rawBody);
  if (msg.body.length() == 0) msg.body = "(empty message)";
  return msg;
}

static bool emailCachedBodyLooksUseful(const String& path)
{
  EmailMessageEntry cached;
  if (!parseCachedEmailFile(path, &cached)) return false;
  cached.body.trim();
  return cached.body.length() > 0 && cached.body != "(empty message)";
}

static bool saveEmailToInbox(const EmailMessageEntry& msg)
{
  if (!ensureEmailDirectories()) return false;
  String fileName = emailSanitizeFileName(msg.uid) + ".txt";
  String path = String(EMAIL_INBOX_DIR) + "/" + fileName;
  if (SD_MMC.exists(path.c_str())) return true;

  File f = SD_MMC.open(path.c_str(), FILE_WRITE);
  if (!f) return false;
  f.println("uid:" + msg.uid);
  f.println("from:" + msg.from);
  f.println("subject:" + msg.subject);
  f.println("date:" + msg.date);
  f.println("body:");
  f.println(msg.body);
  f.close();
  return true;
}

static bool fetchNewPop3Emails()
{
  if (gEmailFetchRunning) return false;
  if (WiFi.status() != WL_CONNECTED) return false;

  EmailLoginConfig cfg;
  if (!loadEmailLoginConfig(&cfg)) return false;
  if (!cfg.pop3Ssl) {
    Serial.println("[EMAIL] Only POP3 over SSL is supported.");
    return false;
  }

  gEmailFetchRunning = true;
  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(15000);

  bool ok = false;
  if (!client.connect(cfg.pop3Server.c_str(), cfg.pop3Port)) {
    Serial.println("[EMAIL] POP3 connect failed");
    gEmailFetchRunning = false;
    return false;
  }

  String answer;
  do {
    if (!emailReadExpectedPrefix(client, "+OK", &answer)) break;
    client.print("USER "); client.print(cfg.user); client.print("\r\n");
    if (!emailReadExpectedPrefix(client, "+OK", &answer)) break;
    client.print("PASS "); client.print(cfg.password); client.print("\r\n");
    if (!emailReadExpectedPrefix(client, "+OK", &answer)) break;
    client.print("UIDL\r\n");
    if (!emailReadExpectedPrefix(client, "+OK", &answer)) break;

    struct UidlEntry {
      int number;
      String uid;
    };
    UidlEntry uidls[MAX_EMAIL_MESSAGES];
    int uidlCount = 0;
    while (uidlCount < MAX_EMAIL_MESSAGES) {
      String line = emailReadLine(client);
      if (line == ".") break;
      int sep = line.indexOf(' ');
      if (sep <= 0) continue;
      uidls[uidlCount].number = line.substring(0, sep).toInt();
      uidls[uidlCount].uid = line.substring(sep + 1);
      uidls[uidlCount].uid.trim();
      uidlCount++;
    }

    int fetched = 0;
    for (int i = uidlCount - 1; i >= 0 && fetched < EMAIL_MAX_FETCH_PER_RUN; i--) {
      String cachePath = String(EMAIL_INBOX_DIR) + "/" + emailSanitizeFileName(uidls[i].uid) + ".txt";
      if (SD_MMC.exists(cachePath.c_str())) {
        if (emailCachedBodyLooksUseful(cachePath)) continue;
        SD_MMC.remove(cachePath.c_str());
      }

      client.print("RETR "); client.print(uidls[i].number); client.print("\r\n");
      if (!emailReadExpectedPrefix(client, "+OK", &answer)) continue;

      String raw;
      while (true) {
        String line = emailReadLine(client, 15000);
        if (line == ".") break;
        if (line.length() == 0 && !client.connected() && !client.available()) break;
        if (line.startsWith("..")) line.remove(0, 1);
        if (raw.length() < EMAIL_MAX_RAW_CHARS) {
          raw += line;
          raw += "\n";
        }
      }

      EmailMessageEntry msg = emailParseRawMessage(uidls[i].uid, raw);
      if (saveEmailToInbox(msg)) fetched++;
    }
    ok = true;
  } while (false);

  client.print("QUIT\r\n");
  client.stop();
  gEmailFetchRunning = false;
  return ok;
}

static String imapQuotedString(const String& value)
{
  String out = "\"";
  for (size_t i = 0; i < value.length(); i++) {
    char c = value[i];
    if (c == '\\' || c == '"') out += '\\';
    out += c;
  }
  out += "\"";
  return out;
}

static String nextImapTag(int * counter)
{
  if (counter == NULL) return "A000";
  (*counter)++;
  char tag[8];
  snprintf(tag, sizeof(tag), "A%03d", *counter);
  return String(tag);
}

static bool imapTaggedLineOk(const String& tag, const String& line)
{
  if (!line.startsWith(tag)) return false;
  int pos = tag.length();
  while (pos < (int)line.length() && line[pos] == ' ') pos++;
  return line.substring(pos).startsWith("OK");
}

static bool imapReadGreeting(WiFiClientSecure& client)
{
  unsigned long start = millis();
  while (millis() - start < 15000) {
    String line = emailReadLine(client, 15000);
    if (line.startsWith("* OK")) return true;
    if (line.startsWith("* BYE") || line.startsWith("* NO") || line.startsWith("* BAD")) return false;
    if (line.length() == 0 && !client.connected() && !client.available()) break;
  }
  return false;
}

static bool imapReadTaggedResponse(WiFiClientSecure& client, const String& tag, String * response, unsigned long timeoutMs = 20000)
{
  if (response != NULL) *response = "";
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    String line = emailReadLine(client, timeoutMs);
    if (response != NULL && response->length() < 3500) {
      *response += line;
      *response += "\n";
    }
    if (line.startsWith(tag)) {
      return imapTaggedLineOk(tag, line);
    }
    if (line.length() == 0 && !client.connected() && !client.available()) break;
  }
  return false;
}

static bool imapSendCommand(WiFiClientSecure& client, int * tagCounter, const String& command, String * response = NULL)
{
  String tag = nextImapTag(tagCounter);
  client.print(tag);
  client.print(" ");
  client.print(command);
  client.print("\r\n");
  return imapReadTaggedResponse(client, tag, response);
}

static int imapParseExistsCount(const String& response)
{
  int start = 0;
  while (start < (int)response.length()) {
    int end = response.indexOf('\n', start);
    if (end < 0) end = response.length();
    String line = response.substring(start, end);
    line.trim();
    if (line.startsWith("* ") && line.endsWith(" EXISTS")) {
      int firstSpace = line.indexOf(' ');
      int secondSpace = line.indexOf(' ', firstSpace + 1);
      if (firstSpace >= 0 && secondSpace > firstSpace) {
        return line.substring(firstSpace + 1, secondSpace).toInt();
      }
    }
    start = end + 1;
  }
  return 0;
}

static String imapParseUidFromLine(const String& line)
{
  int uidPos = line.indexOf("UID ");
  if (uidPos < 0) return "";
  int start = uidPos + 4;
  int end = start;
  while (end < (int)line.length() && isdigit(line[end])) end++;
  return line.substring(start, end);
}

static int imapFetchRecentUidList(WiFiClientSecure& client, int * tagCounter, int existsCount, String * uids, int maxUids)
{
  if (existsCount <= 0 || uids == NULL || maxUids <= 0) return 0;

  int firstSeq = existsCount - maxUids + 1;
  if (firstSeq < 1) firstSeq = 1;

  String tag = nextImapTag(tagCounter);
  client.print(tag);
  client.print(" FETCH ");
  client.print(firstSeq);
  client.print(":* (UID)\r\n");

  int uidCount = 0;
  unsigned long start = millis();
  while (millis() - start < 20000) {
    String line = emailReadLine(client, 20000);
    if (line.startsWith(tag)) {
      if (!imapTaggedLineOk(tag, line)) return 0;
      return uidCount;
    }
    String uid = imapParseUidFromLine(line);
    if (uid.length() > 0 && uidCount < maxUids) {
      uids[uidCount++] = uid;
    }
    if (line.length() == 0 && !client.connected() && !client.available()) break;
  }
  return uidCount;
}

static bool emailReadLiteralBytes(WiFiClientSecure& client, size_t byteCount, String * out, size_t maxStore, unsigned long timeoutMs = 30000)
{
  size_t readCount = 0;
  unsigned long lastDataMs = millis();
  while (readCount < byteCount && millis() - lastDataMs < timeoutMs) {
    while (client.available() && readCount < byteCount) {
      char c = (char)client.read();
      readCount++;
      lastDataMs = millis();
      if (out != NULL && out->length() < maxStore) {
        *out += c;
      }
    }
    if (readCount >= byteCount) break;
    if (!client.connected() && !client.available()) break;
    delay(1);
  }
  return readCount == byteCount;
}

static int imapLiteralSizeFromLine(const String& line)
{
  int open = line.lastIndexOf('{');
  int close = line.lastIndexOf('}');
  if (open < 0 || close <= open) return -1;
  return line.substring(open + 1, close).toInt();
}

static bool imapFetchRawMessage(WiFiClientSecure& client, int * tagCounter, const String& uid, String * raw)
{
  if (raw == NULL) return false;
  *raw = "";

  String tag = nextImapTag(tagCounter);
  client.print(tag);
  client.print(" UID FETCH ");
  client.print(uid);
  client.print(" (BODY.PEEK[])\r\n");

  bool gotLiteral = false;
  bool ok = false;
  unsigned long start = millis();
  while (millis() - start < 45000) {
    String line = emailReadLine(client, 30000);
    int literalSize = imapLiteralSizeFromLine(line);
    if (literalSize >= 0) {
      gotLiteral = emailReadLiteralBytes(client, (size_t)literalSize, raw, EMAIL_MAX_RAW_CHARS);
      continue;
    }
    if (line.startsWith(tag)) {
      ok = imapTaggedLineOk(tag, line);
      break;
    }
    if (line.length() == 0 && !client.connected() && !client.available()) break;
  }

  raw->replace("\r", "");
  return ok && gotLiteral && raw->length() > 0;
}

static bool fetchNewImapEmails()
{
  if (gEmailFetchRunning) return false;
  if (WiFi.status() != WL_CONNECTED) return false;

  EmailLoginConfig cfg;
  if (!loadEmailLoginConfig(&cfg)) return false;
  if (!cfg.imapSsl) {
    Serial.println("[EMAIL] Only IMAP over SSL is supported.");
    return false;
  }

  gEmailFetchRunning = true;
  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(15000);

  bool ok = false;
  if (!client.connect(cfg.imapServer.c_str(), cfg.imapPort)) {
    Serial.println("[EMAIL] IMAP connect failed");
    gEmailFetchRunning = false;
    return false;
  }

  int tagCounter = 0;
  do {
    if (!imapReadGreeting(client)) break;
    if (!imapSendCommand(client, &tagCounter, "LOGIN " + imapQuotedString(cfg.user) + " " + imapQuotedString(cfg.password))) break;

    String selectResponse;
    if (!imapSendCommand(client, &tagCounter, "SELECT " + imapQuotedString(cfg.imapFolder), &selectResponse)) break;
    int existsCount = imapParseExistsCount(selectResponse);
    if (existsCount <= 0) {
      ok = true;
      break;
    }

    String uids[MAX_EMAIL_MESSAGES];
    int uidCount = imapFetchRecentUidList(client, &tagCounter, existsCount, uids, MAX_EMAIL_MESSAGES);
    int fetched = 0;
    for (int i = uidCount - 1; i >= 0 && fetched < EMAIL_MAX_FETCH_PER_RUN; i--) {
      String cacheUid = "imap_" + uids[i];
      String cachePath = String(EMAIL_INBOX_DIR) + "/" + emailSanitizeFileName(cacheUid) + ".txt";
      if (SD_MMC.exists(cachePath.c_str())) {
        if (emailCachedBodyLooksUseful(cachePath)) continue;
        SD_MMC.remove(cachePath.c_str());
      }

      String raw;
      if (!imapFetchRawMessage(client, &tagCounter, uids[i], &raw)) continue;
      EmailMessageEntry msg = emailParseRawMessage(cacheUid, raw);
      if (saveEmailToInbox(msg)) fetched++;
    }
    ok = true;
  } while (false);

  imapSendCommand(client, &tagCounter, "LOGOUT");
  client.stop();
  gEmailFetchRunning = false;
  return ok;
}

static bool fetchNewEmails()
{
  EmailLoginConfig cfg;
  if (!loadEmailLoginConfig(&cfg)) return false;
  if (cfg.protocol == "imap") return fetchNewImapEmails();
  return fetchNewPop3Emails();
}

static bool saveOutgoingEmail(const String& recipient, const String& subject, const String& body, const String& status)
{
  if (!ensureEmailDirectories()) return false;
  String fileName = String("out_") + String((uint32_t)time(NULL)) + "_" + String(millis()) + ".txt";
  String path = String(EMAIL_OUTGOING_DIR) + "/" + fileName;
  File f = SD_MMC.open(path.c_str(), FILE_WRITE);
  if (!f) return false;
  f.println("uid:" + fileName);
  f.println("to:" + recipient);
  f.println("subject:" + subject);
  f.println("date:" + emailFormatRfc2822Date());
  f.println("status:" + status);
  f.println("body:");
  f.println(body);
  f.close();
  return true;
}

static String emailExtractAddress(String value)
{
  value.trim();
  value.replace("\r", "");
  value.replace("\n", "");

  int lt = value.indexOf('<');
  int gt = value.indexOf('>', lt + 1);
  if (lt >= 0 && gt > lt) {
    value = value.substring(lt + 1, gt);
    value.trim();
  }

  if ((value.startsWith("\"") && value.endsWith("\"")) ||
      (value.startsWith("'") && value.endsWith("'"))) {
    value = value.substring(1, value.length() - 1);
    value.trim();
  }

  return value;
}

static bool emailLooksLikeAddress(const String& value)
{
  int at = value.indexOf('@');
  int dot = value.lastIndexOf('.');
  return value.length() >= 5 &&
         at > 0 &&
         dot > at + 1 &&
         dot < (int)value.length() - 1 &&
         value.indexOf(' ') < 0 &&
         value.indexOf('<') < 0 &&
         value.indexOf('>') < 0 &&
         value.indexOf(',') < 0;
}

static String emailHeaderSafe(String value)
{
  value.replace("\r", " ");
  value.replace("\n", " ");
  value.trim();
  return value;
}

static String emailDomainFromAddress(const String& address)
{
  int at = address.indexOf('@');
  if (at >= 0 && at + 1 < (int)address.length()) {
    String domain = address.substring(at + 1);
    domain.trim();
    if (domain.length() > 0) return domain;
  }
  return "fos.local";
}

static bool emailLooksLikeNetcupSystemSender(const String& address)
{
  String domain = emailDomainFromAddress(address);
  domain.toLowerCase();
  return domain.endsWith(".netcup.net") &&
         (domain.indexOf(".mxe") >= 0 || domain.startsWith("mail"));
}

static String emailFormatMailbox(const String& address, String displayName)
{
  displayName = emailHeaderSafe(displayName);
  if (displayName.length() == 0) {
    return "<" + address + ">";
  }
  return "=?UTF-8?B?" + emailBase64Encode(displayName) + "?= <" + address + ">";
}

static String emailFormatRfc2822Date()
{
  if (!isSystemTimeValid()) {
    requestNtpSync(true);
    unsigned long start = millis();
    while (!isSystemTimeValid() && millis() - start < 3000) {
      delay(50);
    }
  }

  time_t nowTs = time(nullptr);
  if (nowTs < 1609459200) nowTs = 1609459200;

  struct tm utcTm;
  gmtime_r(&nowTs, &utcTm);

  static const char * const days[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
  static const char * const months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                   "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

  char buf[48];
  snprintf(
    buf,
    sizeof(buf),
    "%s, %02d %s %04d %02d:%02d:%02d +0000",
    days[utcTm.tm_wday],
    utcTm.tm_mday,
    months[utcTm.tm_mon],
    utcTm.tm_year + 1900,
    utcTm.tm_hour,
    utcTm.tm_min,
    utcTm.tm_sec
  );
  return String(buf);
}

static char emailHexDigit(uint8_t value)
{
  value &= 0x0F;
  return value < 10 ? ('0' + value) : ('A' + value - 10);
}

static void emailAppendQuotedPrintableByte(String * out, uint8_t value)
{
  if (out == NULL) return;
  *out += '=';
  *out += emailHexDigit(value >> 4);
  *out += emailHexDigit(value);
}

static String emailQuotedPrintableEncode(const String& input)
{
  String out;
  int lineLen = 0;

  for (size_t i = 0; i < input.length(); i++) {
    uint8_t c = (uint8_t)input[i];
    if (c == '\r') continue;
    if (c == '\n') {
      out += "\r\n";
      lineLen = 0;
      continue;
    }

    bool atLineEnd = (i + 1 >= input.length() || input[i + 1] == '\n' || input[i + 1] == '\r');
    bool mustEncode = (c == '=') ||
                      (c < 32 && c != '\t') ||
                      (c >= 127) ||
                      ((c == ' ' || c == '\t') && atLineEnd);
    int addLen = mustEncode ? 3 : 1;
    if (lineLen + addLen > 73) {
      out += "=\r\n";
      lineLen = 0;
    }

    if (mustEncode) {
      emailAppendQuotedPrintableByte(&out, c);
    } else {
      out += (char)c;
    }
    lineLen += addLen;
  }

  return out;
}

static void smtpPrintDotStuffedText(WiFiClientSecure& client, const String& content)
{
  int start = 0;
  while (start <= (int)content.length()) {
    int end = content.indexOf('\n', start);
    if (end < 0) end = content.length();
    String line = content.substring(start, end);
    line.replace("\r", "");
    if (line.startsWith(".")) client.print(".");
    client.print(line);
    client.print("\r\n");
    if (end >= (int)content.length()) break;
    start = end + 1;
  }
}

static bool sendSmtpEmail(const String& recipient, const String& subject, const String& body, String * status)
{
  if (status != NULL) *status = "";
  if (WiFi.status() != WL_CONNECTED) {
    if (status != NULL) *status = "No WiFi connection.";
    return false;
  }

  EmailLoginConfig cfg;
  if (!loadEmailLoginConfig(&cfg)) {
    if (status != NULL) *status = "Missing /system/email/login.txt data.";
    return false;
  }
  if (cfg.smtpStartTls || cfg.smtpPort == 587) {
    if (status != NULL) *status = "SMTP 587 uses STARTTLS. Use SSL port 465.";
    Serial.println("[EMAIL] SMTP STARTTLS requested. Use direct SSL/TLS on port 465 for this build.");
    return false;
  }
  if (!cfg.smtpSsl) {
    if (status != NULL) *status = "SMTP needs SSL. Use smtp_ssl=true and port 465.";
    return false;
  }

  String fromSource = cfg.fromEmail.length() > 0 ? cfg.fromEmail : cfg.email;
  String fromAddress = emailExtractAddress(fromSource);
  String replyToAddress = emailExtractAddress(cfg.replyTo.length() > 0 ? cfg.replyTo : fromAddress);
  String toAddress = emailExtractAddress(recipient);
  if (!emailLooksLikeAddress(fromAddress)) {
    if (status != NULL) *status = "Invalid from_email/email address in login.txt.";
    return false;
  }
  if (!emailLooksLikeAddress(replyToAddress)) {
    if (status != NULL) *status = "Invalid reply_to address in login.txt.";
    return false;
  }
  if (!cfg.allowTechnicalSender && emailLooksLikeNetcupSystemSender(fromAddress)) {
    if (status != NULL) *status = "DMARC risk: set from_email to your real mailbox/domain.";
    Serial.println("[EMAIL] Refusing likely Netcup system sender. Set from_email to a real mailbox/domain authorized on this SMTP account.");
    return false;
  }
  if (!emailLooksLikeAddress(toAddress)) {
    if (status != NULL) *status = "Invalid recipient address.";
    return false;
  }

  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(15000);
  Serial.print("[EMAIL] SMTP connect ");
  Serial.print(cfg.smtpServer);
  Serial.print(":");
  Serial.println(cfg.smtpPort);
  if (!client.connect(cfg.smtpServer.c_str(), cfg.smtpPort)) {
    if (status != NULL) {
      *status = "SMTP connect failed: ";
      *status += cfg.smtpServer;
      *status += ":";
      *status += String(cfg.smtpPort);
    }
    Serial.println("[EMAIL] SMTP connect failed");
    return false;
  }

  String answer;
  bool ok = false;
  do {
    if (!smtpExpectCode(client, 220, &answer)) break;
    client.print("EHLO ");
    client.print(emailDomainFromAddress(fromAddress));
    client.print("\r\n");
    if (!smtpExpectCode(client, 250, &answer)) break;
    client.print("AUTH LOGIN\r\n");
    if (!smtpExpectCode(client, 334, &answer)) break;
    client.print(emailBase64Encode(cfg.user)); client.print("\r\n");
    if (!smtpExpectCode(client, 334, &answer)) break;
    client.print(emailBase64Encode(cfg.password)); client.print("\r\n");
    if (!smtpExpectCode(client, 235, &answer)) break;
    client.print("MAIL FROM:<"); client.print(fromAddress); client.print(">\r\n");
    if (!smtpExpectCode(client, 250, &answer)) break;
    client.print("RCPT TO:<"); client.print(toAddress); client.print(">\r\n");
    if (!smtpExpectCode(client, 250, &answer)) break;
    client.print("DATA\r\n");
    if (!smtpExpectCode(client, 354, &answer)) break;

    client.print("From: ");
    client.print(emailFormatMailbox(fromAddress, cfg.senderName));
    client.print("\r\n");
    client.print("To: <");
    client.print(toAddress);
    client.print(">\r\n");
    client.print("Date: ");
    client.print(emailFormatRfc2822Date());
    client.print("\r\n");
    client.print("Message-ID: <");
    client.print(String((uint32_t)time(NULL)));
    client.print(".");
    client.print(String((uint32_t)millis()));
    client.print(".");
    client.print(String((uint32_t)esp_random(), HEX));
    client.print("@");
    client.print(emailDomainFromAddress(fromAddress));
    client.print(">\r\n");
    client.print("Reply-To: <");
    client.print(replyToAddress);
    client.print(">\r\n");
    client.print("Subject: =?UTF-8?B?");
    client.print(emailBase64Encode(emailHeaderSafe(subject)));
    client.print("?=\r\n");
    client.print("MIME-Version: 1.0\r\n");
    client.print("Content-Type: text/plain; charset=UTF-8\r\n");
    client.print("Content-Transfer-Encoding: quoted-printable\r\n\r\n");

    String qpBody = emailQuotedPrintableEncode(body);
    smtpPrintDotStuffedText(client, qpBody);
    client.print(".\r\n");
    if (!smtpExpectCode(client, 250, &answer)) break;
    ok = true;
  } while (false);

  if (!ok && status != NULL) {
    if (answer.length() > 0) *status = "SMTP error: " + answer;
    else *status = "SMTP error.";
  }
  client.print("QUIT\r\n");
  client.stop();
  if (ok && status != NULL) *status = "Email sent.";
  return ok;
}

static bool emailOutgoingTabActive()
{
  return ui_TabView1 != NULL && lv_tabview_get_tab_act(ui_TabView1) == 1;
}

static void resetEmailMessageScroll()
{
  if (uic_EmailMessageLabel == NULL) return;
  lv_obj_t * scrollArea = lv_obj_get_parent(uic_EmailMessageLabel);
  if (scrollArea != NULL) {
    lv_obj_scroll_to_y(scrollArea, 0, LV_ANIM_OFF);
  }
}

static void showSelectedEmail()
{
  if (uic_EmailMessageContainer == NULL) return;

  bool outgoing = emailOutgoingTabActive();
  lv_obj_t * roller = outgoing ? uic_EmailRollerOutgoing : uic_EmailRollerInbox;
  EmailMessageEntry * messages = outgoing ? gOutgoingEmailMessages : gEmailMessages;
  const uint8_t messageCount = outgoing ? gOutgoingEmailMessageCount : gEmailMessageCount;
  if (roller == NULL) return;

  if (messageCount == 0) {
    lv_label_set_text(uic_EmailNameLabel, outgoing ? "Outgoing" : "Inbox");
    lv_label_set_text(uic_EmailSubjectLabel, outgoing ? "No outgoing emails" : "No cached emails");
    lv_label_set_text(uic_EmailMessageLabel, outgoing
      ? "No sent emails have been saved yet."
      : "No email has been downloaded yet. Check WiFi and /system/email/login.txt.");
    resetEmailMessageScroll();
    lv_obj_clear_flag(uic_EmailMessageContainer, LV_OBJ_FLAG_HIDDEN);
    return;
  }

  int selected = lv_roller_get_selected(roller);
  if (selected < 0 || selected >= messageCount) selected = 0;
  EmailMessageEntry& msg = messages[selected];
  String headerName = outgoing ? (String("To: ") + (msg.to.length() ? msg.to : msg.from)) : msg.from;
  String headerSubject = msg.subject;
  if (outgoing && msg.status.length() > 0) {
    headerSubject += " (" + msg.status + ")";
  }
  lv_label_set_text(uic_EmailNameLabel, headerName.c_str());
  lv_label_set_text(uic_EmailSubjectLabel, headerSubject.c_str());
  lv_label_set_long_mode(uic_EmailMessageLabel, LV_LABEL_LONG_WRAP);
  lv_label_set_text(uic_EmailMessageLabel, msg.body.c_str());
  resetEmailMessageScroll();
  lv_obj_clear_flag(uic_EmailMessageContainer, LV_OBJ_FLAG_HIDDEN);
}

static void emailSelectEvent(lv_event_t * e)
{
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  showSelectedEmail();
}

static void emailTextAreaEvent(lv_event_t * e)
{
  lv_event_code_t code = lv_event_get_code(e);
  if (code != LV_EVENT_FOCUSED && code != LV_EVENT_CLICKED) return;
  lv_obj_t * ta = lv_event_get_target_obj(e);
  if (uic_NewEmailKeyboard != NULL && ta != NULL) {
    lv_keyboard_set_textarea(uic_NewEmailKeyboard, ta);
  }
}

static void emailSendButtonEvent(lv_event_t * e)
{
  SendEmail(e);
}

extern "C" void SendEmail(lv_event_t * e)
{
  if (e != NULL && lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  unsigned long nowMs = millis();
  if (nowMs - gEmailLastSendEventMs < 800) return;
  gEmailLastSendEventMs = nowMs;

  if (uic_EmailAddressTextArea == NULL || uic_SubjectTextArea == NULL || ui_MessageTextArea == NULL) return;

  String recipient = lv_textarea_get_text(uic_EmailAddressTextArea);
  String subject = lv_textarea_get_text(uic_SubjectTextArea);
  String body = lv_textarea_get_text(ui_MessageTextArea);
  recipient.trim();
  subject.trim();

  String status;
  bool ok = false;
  if (recipient.length() == 0) {
    status = "Please enter a recipient.";
  } else {
    ok = sendSmtpEmail(recipient, subject, body, &status);
    saveOutgoingEmail(recipient, subject, body, ok ? "sent" : "error");
    loadCachedOutgoingEmails();
    fillEmailRollers();
  }

  if (uic_NewEmailContainer != NULL) {
    lv_obj_add_flag(uic_NewEmailContainer, LV_OBJ_FLAG_HIDDEN);
  }
  if (uic_EmailMessageContainer != NULL) {
    lv_label_set_text(uic_EmailNameLabel, (String("To: ") + recipient).c_str());
    lv_label_set_text(uic_EmailSubjectLabel, subject.length() ? subject.c_str() : "(no subject)");
    lv_label_set_long_mode(uic_EmailMessageLabel, LV_LABEL_LONG_WRAP);
    lv_label_set_text(uic_EmailMessageLabel, status.c_str());
    resetEmailMessageScroll();
    lv_obj_clear_flag(uic_EmailMessageContainer, LV_OBJ_FLAG_HIDDEN);
  }

  if (ok) {
    lv_textarea_set_text(uic_EmailAddressTextArea, "");
    lv_textarea_set_text(uic_SubjectTextArea, "");
    lv_textarea_set_text(ui_MessageTextArea, "");
  }
}

static void renderEmailApp()
{
  resetEmailAppState();
  gEmailUiVisible = true;

  lv_obj_set_style_bg_color(uic_AppContentArea, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_bg_opa(uic_AppContentArea, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_clear_flag(uic_AppContentArea, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scrollbar_mode(uic_AppContentArea, LV_SCROLLBAR_MODE_OFF);

  ui_Email_screen_init();
  if (ui_Email == NULL) return;

  while (lv_obj_get_child(ui_Email, 0) != NULL) {
    lv_obj_t * child = lv_obj_get_child(ui_Email, 0);
    lv_obj_set_parent(child, uic_AppContentArea);
  }

  if (uic_EmailMessageContainer != NULL) {
    lv_obj_add_flag(uic_EmailMessageContainer, LV_OBJ_FLAG_HIDDEN);
  }
  if (uic_NewEmailContainer != NULL) {
    lv_obj_add_flag(uic_NewEmailContainer, LV_OBJ_FLAG_HIDDEN);
  }
  if (uic_EmailMessageLabel != NULL) {
    lv_label_set_long_mode(uic_EmailMessageLabel, LV_LABEL_LONG_WRAP);
  }

  if (ui_EmailSelect != NULL) {
    lv_obj_add_event_cb(ui_EmailSelect, emailSelectEvent, LV_EVENT_CLICKED, NULL);
  }
  if (ui_EmailSend != NULL) {
    lv_obj_add_event_cb(ui_EmailSend, emailSendButtonEvent, LV_EVENT_CLICKED, NULL);
  }
  if (uic_EmailAddressTextArea != NULL) {
    lv_obj_add_event_cb(uic_EmailAddressTextArea, emailTextAreaEvent, LV_EVENT_ALL, NULL);
  }
  if (uic_SubjectTextArea != NULL) {
    lv_obj_add_event_cb(uic_SubjectTextArea, emailTextAreaEvent, LV_EVENT_ALL, NULL);
  }
  if (ui_MessageTextArea != NULL) {
    lv_obj_add_event_cb(ui_MessageTextArea, emailTextAreaEvent, LV_EVENT_ALL, NULL);
  }

  ensureEmailDirectories();
  loadCachedEmails();
  loadCachedOutgoingEmails();
  fillEmailRollers();
  if (WiFi.status() == WL_CONNECTED) {
    fetchNewEmails();
    loadCachedEmails();
    loadCachedOutgoingEmails();
    fillEmailRollers();
  }

  if (ui_HomeButton3 != NULL) {
    lv_obj_move_foreground(ui_HomeButton3);
  }
}

static void showAppContentForIndex(int appIndex)
{
  if (appIndex < 0 || appIndex >= gLauncherAppCount) return;
  gCurrentAppIndex = appIndex;
  LauncherAppEntry &app = gLauncherApps[appIndex];

  _ui_screen_change(&ui_AppContent, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_AppContent_screen_init);

  if (uic_AppContentArea == NULL) return;

  clearAppContentArea();

  lv_obj_set_style_pad_all(uic_AppContentArea, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_bg_color(uic_AppContentArea, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_bg_opa(uic_AppContentArea, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);

  if (app.folderName == "email") {
    renderEmailApp();
    return;
  }

  // Every SD app requires a valid manifest, including UI-only apps.
  {
    const String appDirectory = String(APPS_DIR) + "/" + app.folderName;
    FAppManifest activeManifest;
    if (activeManifest.load(SD_MMC, (appDirectory + "/app.json").c_str()) != FAppManifestStatus::Ready ||
        strcmp(activeManifest.type(), "email") == 0) {
      Serial.printf("[FAPP] Cannot load active manifest: %s\n", activeManifest.errorMessage());
      lv_obj_t * errorLabel = lv_label_create(uic_AppContentArea);
      lv_label_set_text(errorLabel, "Invalid app manifest");
      lv_obj_center(errorLabel);
      return;
    }
    const FAppStoragePolicy * storagePolicy = &activeManifest.storagePolicy();
    const bool layoutRendered = renderAppLayout(app, activeManifest);
    gFAppUiApi.configureFileContext(SD_MMC, appDirectory.c_str(), storagePolicy);
    const FAppLoaderStatus loaderStatus = gFAppLoader.prepare(
      appDirectory.c_str(),
      activeManifest.layout(),
      activeManifest.executable());

    if (loaderStatus == FAppLoaderStatus::ExecutableReady) {
      gFAppTimerIntervalMs = 60000UL;
      gFAppRestartPending = false;
      const bool runtimeLoaded =
        gFAppRuntime.begin(SD_MMC, gFAppLoader, gFAppUiApi, activeManifest.permissions(), &gFAppHttpApi);
      if (runtimeLoaded) {
        gFAppHttpApi.configure(
          SD_MMC, appDirectory.c_str(), fappPlayAudioFile,
          fappRequestSystemRestart, fappStartTimer, storagePolicy);
        gFAppHttpApi.setAudioControl(fappControlAudio);
      }
      if (runtimeLoaded && gFAppRuntime.start()) {
        gFAppLastTimerMs = millis();
        gFAppEventBridge.attach(gFAppRuntime, gFAppUiRegistry);
        Serial.printf("[FAPP] Runtime started: %s (%u bytes).\n",
          gFAppLoader.executablePath(), static_cast<unsigned int>(gFAppLoader.executableSize()));
      } else {
        Serial.printf("[FAPP] Runtime start failed: %s.\n", gFAppRuntime.errorMessage());
      }
    } else if (loaderStatus == FAppLoaderStatus::LegacyUiOnly) {
      Serial.println("[FAPP] Legacy UI app without executable bytecode.");
    } else if (loaderStatus != FAppLoaderStatus::Idle) {
      Serial.printf("[FAPP] Loader preparation failed with status %u.\n", static_cast<unsigned int>(loaderStatus));
    }

    if (layoutRendered) return;
    renderAppTextContent(app, activeManifest);
    return;
  }
}

static void launcherAppTileEvent(lv_event_t * e)
{
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

  uint8_t * appIndex = static_cast<uint8_t *>(lv_event_get_user_data(e));
  if (appIndex == NULL) return;

  if (*appIndex < gLauncherAppCount) gPendingAppOpen = *appIndex;
}

static void drawLauncherApps()
{
  if (ui_AppL1 == NULL || ui_AppL2 == NULL || ui_AppL3 == NULL ||
      ui_AppL4 == NULL || ui_AppL5 == NULL || ui_AppL6 == NULL || ui_AppL7 == NULL) return;

  for (uint8_t i = 0; i < MAX_LAUNCHER_APPS; i++) {
    lv_obj_t * slot = getLauncherSlotByIndex(i);
    if (slot == NULL) continue;

    clearLauncherPage(slot);

    int8_t appIndex = -1;
    if (AppStoreHasExplicitLauncherAssignments()) {
      const String assignedFolder = AppStoreGetAssignedFolder(i);
      for (uint8_t candidate = 0; candidate < gLauncherAppCount; ++candidate) {
        if (gLauncherApps[candidate].folderName == assignedFolder) {
          appIndex = candidate;
          break;
        }
      }
    } else if (i < gLauncherAppCount) {
      appIndex = i;
    }

    if (appIndex < 0) {
      lv_obj_t * emptyLabel = lv_label_create(slot);
      lv_label_set_text(emptyLabel, "Leer");
      lv_obj_center(emptyLabel);
      continue;
    }

    lv_obj_t * appBtn = lv_btn_create(slot);
    lv_obj_set_size(appBtn, lv_pct(100), lv_pct(100));
    lv_obj_center(appBtn);
    lv_obj_clear_flag(appBtn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(appBtn, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    ui_object_set_themeable_style_property(appBtn, LV_PART_MAIN| LV_STATE_DEFAULT, LV_STYLE_BG_COLOR, _ui_theme_color_MainTheme);
    ui_object_set_themeable_style_property(appBtn, LV_PART_MAIN| LV_STATE_DEFAULT, LV_STYLE_BG_OPA, _ui_theme_alpha_MainTheme);

    lv_obj_t * appLabel = lv_label_create(appBtn);
    String tileText = gLauncherApps[appIndex].displayName;
    if (gLauncherApps[appIndex].iconText.length() > 0) {
      tileText = gLauncherApps[appIndex].iconText + "\n" + gLauncherApps[appIndex].displayName;
    }
    lv_label_set_text(appLabel, tileText.c_str());
    lv_obj_set_width(appLabel, lv_pct(90));
    lv_label_set_long_mode(appLabel, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(appLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(appLabel);

    gLauncherAppIndices[i] = static_cast<uint8_t>(appIndex);
    lv_obj_add_event_cb(appBtn, launcherAppTileEvent, LV_EVENT_CLICKED, &gLauncherAppIndices[i]);
  }
}

extern "C" void StartAppLauncher_Data(lv_event_t * e)
{
  (void)e;
  AppStoreEnsureSystemFiles(SD_MMC);
  loadAppsFromSdCard();
  drawLauncherApps();
}

extern "C" lv_obj_t * PrepareAppStoreContent_Data(void)
{
  gPendingAppOpen = -1;
  gCurrentAppIndex = -1;
  _ui_screen_change(&ui_AppContent, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_AppContent_screen_init);
  if (uic_AppContentArea == NULL) return NULL;

  clearAppContentArea();
  lv_obj_set_style_pad_all(uic_AppContentArea, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_bg_color(uic_AppContentArea, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_bg_opa(uic_AppContentArea, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_clear_flag(uic_AppContentArea, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scrollbar_mode(uic_AppContentArea, LV_SCROLLBAR_MODE_OFF);
  return uic_AppContentArea;
}

static void refreshVisibleSdAppForThemeChange()
{
  if (gCurrentAppIndex < 0) return;
  if (ui_AppContent == NULL) return;
  if (lv_scr_act() != ui_AppContent) return;

  if (gFAppRuntime.isActive()) {
    // Preserve globals and call state. The app may restyle itself in app.theme_changed.
    gFAppRuntime.notifyThemeChanged();
    return;
  }
  showAppContentForIndex(gCurrentAppIndex);
}

extern "C" void UnloadApp_Data(lv_event_t * e)
{
  (void)e;
  gPendingAppOpen = -1;
  gCurrentAppIndex = -1;
  clearAppContentArea();
  resetEmailAppState();
  StartAppLauncher_Data(NULL);
}

/* ================= SD INIT ================= */
void initSD()
{
  if (board_storage_begin()) {
    sd_ok = true;
    Serial.println("SD Karte initialisiert");

    if (!SD_MMC.exists(TEXT_DIR)) {
      SD_MMC.mkdir(TEXT_DIR);
      Serial.println("Ordner /text erstellt");
    }

    if (!SD_MMC.exists(MUSIC_FILES_DIR)) {
      SD_MMC.mkdir(MUSIC_FILES_DIR);
      Serial.println("Ordner /music/files erstellt");
    }

    if (!SD_MMC.exists(WEBRADIO_DIR)) {
      SD_MMC.mkdir(WEBRADIO_DIR);
      Serial.println("Ordner /music/webradio erstellt");
    }

    ensureAppsDirectory();


    if (!SD_MMC.exists("/system")) {
      SD_MMC.mkdir("/system");
      Serial.println("Ordner /system erstellt");
    }

    if (!SD_MMC.exists(WIFI_DIR)) {
      SD_MMC.mkdir(WIFI_DIR);
      Serial.println("Ordner /system/wifi erstellt");
    }

    if (!SD_MMC.exists(TIMEZONE_DIR)) {
      SD_MMC.mkdir(TIMEZONE_DIR);
      Serial.println("Ordner /system/timezone erstellt");
    }

    if (!SD_MMC.exists(DISPLAY_DIR)) {
      SD_MMC.mkdir(DISPLAY_DIR);
      Serial.println("Ordner /system/display erstellt");
    }

    if (!SD_MMC.exists(UPDATE_DIR)) {
      SD_MMC.mkdir(UPDATE_DIR);
      Serial.println("Ordner /system/update erstellt");
    }

    AppStoreEnsureSystemFiles(SD_MMC);

    ensureEmailDirectories();

  } else {
    sd_ok = false;
    Serial.println("SD Karte NICHT gefunden");
  }
}


/* ================= SD READ ================= */
void readSDInfo()
{
  if (!sd_ok) return;

  totalBytes = SD_MMC.totalBytes();
  usedBytes  = SD_MMC.usedBytes();
  freeBytes  = totalBytes - usedBytes;

  if (totalBytes > 0) {
    usedPercent = (usedBytes * 100) / totalBytes;
  } else {
    usedPercent = 0;
  }
}

/* =========================================================
   WI-FI
   ========================================================= */
unsigned long lastReconnectAttempt = 0;
volatile bool wifiConnecting = false;
TaskHandle_t wifiReconnectTaskHandle = nullptr;
extern "C" void SaveWifiConnection_Data(lv_event_t * e)
{
  (void)e;
  // USB is its own connection setting: save it even with Wi-Fi off, no scanned
  // network, an empty password or no SD card. Store in NVS, not on the SD.
  if (ui_USBStorageSwitch != nullptr) {
    const bool desired = lv_obj_has_state(ui_USBStorageSwitch, LV_STATE_CHECKED);
    if (desired && fos_usb_keyboard_enabled()) {
      usbModeNotice("Disable the USB keyboard before enabling USB storage.");
    } else if (!fos_usb_storage_set_enabled(desired)) {
      usbModeNotice("Could not save USB storage setting.");
    } else if (desired && fos_usb_keyboard_host_reserved()) {
      usbModeNotice("USB storage is saved. Restart the display to change the USB-A port to storage mode.");
    }
    if (fos_usb_storage_enabled()) lv_obj_add_state(ui_USBStorageSwitch, LV_STATE_CHECKED);
    else lv_obj_remove_state(ui_USBStorageSwitch, LV_STATE_CHECKED);
  }
  if (!sd_ok) return;
  if (!uic_WifiSelectorDropdown || !uic_TextAreaWifiPassword) return;
  if (gScannedNetworkCount == 0) return;

  uint16_t selected = lv_dropdown_get_selected(uic_WifiSelectorDropdown);
  if (selected >= (uint16_t)gScannedNetworkCount) return;

  const char* ssid = gScannedNetworks[selected].ssid.c_str();
  const char* pass = lv_textarea_get_text(uic_TextAreaWifiPassword);

  if (strlen(ssid) == 0) return;

  String encryptedPassword;
  if (!SecureCredentials::encrypt(String(pass), &encryptedPassword)) {
    Serial.println("[SECURITY] WLAN-Passwort konnte nicht verschlüsselt werden; Profil wurde nicht gespeichert.");
    return;
  }

  File f = SD_MMC.open(WIFI_FILE, FILE_APPEND);
  if (!f) {
    SecureCredentials::clear(&encryptedPassword);
    return;
  }

  f.print(ssid);
  f.print("|");
  f.println(encryptedPassword);
  f.close();
  SecureCredentials::clear(&encryptedPassword);

  Serial.println("WLAN Profil verschlüsselt hinzugefügt");
}

int loadWifiProfiles(WifiProfile profiles[])
{
  if (!sd_ok) return 0;
  recoverCredentialFileIfNeeded(WIFI_FILE, WIFI_FILE_BACKUP);
  if (!SD_MMC.exists(WIFI_FILE)) return 0;

  // Only rewrite the file when a legacy clear-text entry is actually present.
  // This avoids an unnecessary complete SD-card write on every Wi-Fi reconnect.
  bool needsMigration = false;
  File inspection = SD_MMC.open(WIFI_FILE, FILE_READ);
  if (!inspection) return 0;
  while (inspection.available() && !needsMigration) {
    String line = inspection.readStringUntil('\n');
    line.replace("\r", "");
    line.trim();
    if (line.length() == 0) continue;

    const int separator = line.indexOf('|');
    if (separator >= 0) {
      String storedPassword = line.substring(separator + 1);
      storedPassword.trim();
      needsMigration = !SecureCredentials::isEncrypted(storedPassword);
      SecureCredentials::clear(&storedPassword);
    }
  }
  inspection.close();

  File f = SD_MMC.open(WIFI_FILE, FILE_READ);
  if (!f) return 0;

  File migratedFile;
  bool canMigrate = false;
  if (needsMigration) {
    if (SD_MMC.exists(WIFI_FILE_TEMP)) SD_MMC.remove(WIFI_FILE_TEMP);
    migratedFile = SD_MMC.open(WIFI_FILE_TEMP, FILE_WRITE);
    canMigrate = static_cast<bool>(migratedFile);
  }
  bool migrationNeeded = false;
  bool migrationFailed = false;

  int count = 0;

  while (f.available()) {
    String originalLine = f.readStringUntil('\n');
    originalLine.replace("\r", "");
    String line = originalLine;
    line.trim();
    if (line.length() == 0) {
      if (canMigrate) migratedFile.println();
      continue;
    }

    int sep = line.indexOf('|');
    if (sep < 0) {
      if (canMigrate) migratedFile.println(originalLine);
      continue;
    }

    String ssid = line.substring(0, sep);
    String storedPassword = line.substring(sep + 1);
    ssid.trim();
    storedPassword.trim();

    String plainPassword;
    const bool passwordOk = decodeStoredCredential(storedPassword, &plainPassword);
    String valueForSd = storedPassword;

    if (!SecureCredentials::isEncrypted(storedPassword)) {
      if (canMigrate && SecureCredentials::encrypt(storedPassword, &valueForSd)) {
        migrationNeeded = true;
      } else {
        migrationFailed = true;
      }
    }

    if (canMigrate) {
      migratedFile.print(ssid);
      migratedFile.print("|");
      migratedFile.println(valueForSd);
    }

    if (passwordOk && count < MAX_WIFI_PROFILES) {
      profiles[count].ssid = ssid;
      profiles[count].pass = plainPassword;
      count++;
    } else if (!passwordOk) {
      Serial.println("[SECURITY] Ein WLAN-Passwort kann auf diesem Gerät nicht entschlüsselt werden.");
    }

    SecureCredentials::clear(&plainPassword);
    SecureCredentials::clear(&valueForSd);
    SecureCredentials::clear(&storedPassword);
  }

  f.close();

  if (canMigrate) {
    migratedFile.flush();
    migratedFile.close();
  }

  bool migrationSucceeded = !needsMigration;
  if (needsMigration && migrationNeeded && !migrationFailed && canMigrate) {
    migrationSucceeded = installMigratedCredentialFile(WIFI_FILE, WIFI_FILE_TEMP, WIFI_FILE_BACKUP);
    Serial.println(migrationSucceeded
      ? "[SECURITY] WLAN-Passwörter auf der SD-Karte verschlüsselt."
      : "[SECURITY] Migration der WLAN-Passwörter konnte nicht abgeschlossen werden.");
  } else if (needsMigration) {
    if (canMigrate) SD_MMC.remove(WIFI_FILE_TEMP);
    Serial.println("[SECURITY] Mindestens ein Klartext-WLAN-Passwort konnte nicht migriert werden.");
  }

  // Fail closed: do not use clear-text credentials when their secure rewrite
  // could not be completed. The original file remains available for a retry.
  if (!migrationSucceeded) {
    for (int i = 0; i < count; ++i) {
      SecureCredentials::clear(&profiles[i].pass);
    }
    count = 0;
  }

  return count;
}

bool connectKnownWifi(bool updateUiState = true)
{
  if (!gWifiEnabled) return false;

  WifiProfile profiles[MAX_WIFI_PROFILES];
  int profileCount = loadWifiProfiles(profiles);

  if (profileCount == 0) {
    Serial.println("Keine WLAN Profile gespeichert");
    return false;
  }

  Serial.println("Scanne WLANs...");
  int n = WiFi.scanNetworks();
  if (n <= 0) {
    WiFi.scanDelete();
    Serial.println("Keine WLANs gefunden");
    return false;
  }

  int bestProfile = -1;
  int bestRSSI = -999;
  int32_t bestChannel = 0;
  uint8_t bestBssid[6] = { 0 };
  bool bestBssidValid = false;

  // 🔍 Alle gefundenen WLANs mit gespeicherten vergleichen
  for (int i = 0; i < n; i++) {
    String foundSSID = WiFi.SSID(i);
    int rssi = WiFi.RSSI(i);

    for (int p = 0; p < profileCount; p++) {
      if (foundSSID == profiles[p].ssid) {

        Serial.printf(
          "Bekanntes WLAN gefunden: %s (RSSI %d)\n",
          foundSSID.c_str(), rssi
        );

        if (rssi > bestRSSI) {
          bestRSSI = rssi;
          bestProfile = p;
          bestChannel = WiFi.channel(i);
          const uint8_t *bssid = WiFi.BSSID(i);
          if (bssid != nullptr) {
            memcpy(bestBssid, bssid, sizeof(bestBssid));
            bestBssidValid = true;
          }
        }
      }
    }
  }

  if (bestProfile < 0) {
    WiFi.scanDelete();
    Serial.println("Kein bekanntes WLAN erreichbar");
    return false;
  }

  // Copy the selected credentials before releasing the scan records.
  const String selectedSsid = profiles[bestProfile].ssid;
  const String selectedPass = profiles[bestProfile].pass;
  WiFi.scanDelete();

  Serial.println("Verbinde bestes WLAN: " + profiles[bestProfile].ssid);
  WiFi.begin(
    selectedSsid.c_str(),
    selectedPass.c_str(),
    bestChannel,
    bestBssidValid ? bestBssid : nullptr,
    true
  );

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED &&
         millis() - start < 20000) {
    delay(200);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWLAN verbunden!");
    Serial.println(WiFi.localIP());

    if (updateUiState) updateWifiIcon();
    return true;
  }

  Serial.printf("\nVerbindung fehlgeschlagen (Status %d)\n", static_cast<int>(WiFi.status()));
  WiFi.disconnect(false, false);
  if (updateUiState) updateWifiIcon();
  return false;

}

void wifiReconnectTaskRunner(void* parameter)
{
  (void)parameter;

  WiFi.disconnect(false, false);
  delay(250);

  if (connectKnownWifi(false)) {
    requestNtpSync(true);
  }

  OTARecovery_SetWifiBusy(false);
  wifiConnecting = false;
  wifiReconnectTaskHandle = nullptr;
  vTaskDelete(nullptr);
}

void reconnectWifi()
{
  if (!gWifiEnabled) return;
  if (wifiConnecting) return;
  if (OTARecovery_IsNetworkBusy()) return;

  wifiConnecting = true;
  OTARecovery_SetWifiBusy(true);

  Serial.println("Starte WLAN Reconnect (async)...");

  BaseType_t created = xTaskCreate(
    wifiReconnectTaskRunner,
    "wifi_reconnect",
    8192,
    nullptr,
    1,
    &wifiReconnectTaskHandle
  );

  if (created != pdPASS) {
    Serial.println("WLAN Task konnte nicht gestartet werden");
    wifiConnecting = false;
    OTARecovery_SetWifiBusy(false);
    wifiReconnectTaskHandle = nullptr;
  }
}

extern "C" void runWifiConnection_Data(lv_event_t * e)
{
  (void)e;

  gWifiEnabled = true;
  saveWifiEnabledState(true);

  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, false);
  delay(100);

  updateWifiSelectorDropdown();
  reconnectWifi();
}

extern "C" void StopWifiConnection_Data(lv_event_t * e)
{
  (void)e;

  gWifiEnabled = false;
  saveWifiEnabledState(false);

  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  gScannedNetworkCount = 0;
  updateWifiIcon();
}

void updateWifiIcon()
{
  if (WiFi.status() == WL_CONNECTED) {
    // Icon anzeigen
    lv_obj_clear_flag(uic_WiFiImage, LV_OBJ_FLAG_HIDDEN);
  } else {
    // Icon ausblenden
    lv_obj_add_flag(uic_WiFiImage, LV_OBJ_FLAG_HIDDEN);
  }
}

/* =========================================================
   SYSTEM INFO
   ========================================================= */
extern "C" void updateSystemInfoData(void)
{
  char buf[256];

  esp_chip_info_t chip_info;
  esp_chip_info(&chip_info);

  const char * model = "ESP32";
  switch (chip_info.model) {
    case CHIP_ESP32:   model = "ESP32"; break;
    case CHIP_ESP32S2: model = "ESP32-S2"; break;
    case CHIP_ESP32S3: model = "ESP32-S3"; break;
    case CHIP_ESP32C3: model = "ESP32-C3"; break;
    case CHIP_ESP32P4: model = "ESP32-P4"; break;
    default:           model = "Unbekannt"; break;
  }

  uint64_t chip_id = ESP.getEfuseMac();

  snprintf(
    buf,
    sizeof(buf),
    "Modell : %s\n"
    "Kerne  : %d\n"
    "RAM    : %d Bytes\n"
    "CPU    : %d MHz\n"
    "ChipID : %04X%08X",
    model,
    chip_info.cores,
    esp_get_free_heap_size(),
    ESP.getCpuFreqMHz(),
    (uint16_t)(chip_id >> 32),
    (uint32_t)chip_id
  );

  lv_label_set_text(ui_systemInfoLabel, buf);
}

/* =========================================================
   SD UI UPDATE (LABEL + BAR)
   ========================================================= */
void updateSDUIData(void)
{
  char buf[128];

  if (!sd_ok) {
    lv_label_set_text(uic_LabelSDInfo, "SD Karte nicht vorhanden");
    lv_bar_set_value(uic_BarSD, 0, LV_ANIM_OFF);
    return;
  }

  readSDInfo();

  float totalGB = totalBytes / 1024.0 / 1024.0 / 1024.0;
  float freeGB  = freeBytes  / 1024.0 / 1024.0 / 1024.0;

  snprintf(
    buf,
    sizeof(buf),
    "SD Karte\nGesamt: %.2f GB\nFrei: %.2f GB",
    totalGB,
    freeGB
  );

  lv_label_set_text(uic_LabelSDInfo, buf);
  lv_bar_set_value(uic_BarSD, usedPercent, LV_ANIM_ON);
}

static String getStorageManagerParentPath(const String& path)
{
  if (path.length() == 0 || path == "/") return "/";

  String clean = path;
  while (clean.length() > 1 && clean.endsWith("/")) {
    clean.remove(clean.length() - 1);
  }

  int slash = clean.lastIndexOf('/');
  if (slash <= 0) return "/";
  return clean.substring(0, slash);
}

static String joinStorageManagerPath(const String& base, const String& name)
{
  if (base.length() == 0 || base == "/") {
    return String("/") + name;
  }
  return base + "/" + name;
}

static bool isProtectedStoragePath(const String& path)
{
  String clean = path;
  clean.trim();

  while (clean.length() > 1 && clean.endsWith("/")) {
    clean.remove(clean.length() - 1);
  }

  if (clean == "/system" || clean.startsWith("/system/")) {
    return true;
  }

  if (clean == "/apps") {
    return true;
  }

  return false;
}

static bool removeStoragePathRecursive(const String& path)
{
  String clean = path;
  clean.trim();

  while (clean.length() > 1 && clean.endsWith("/")) {
    clean.remove(clean.length() - 1);
  }

  if (clean.length() == 0 || clean == "/") {
    return false;
  }

  if (!SD_MMC.exists(clean.c_str())) {
    return false;
  }

  File target = SD_MMC.open(clean.c_str(), FILE_READ);
  if (!target) {
    return false;
  }

  bool isDirectory = target.isDirectory();
  target.close();

  if (!isDirectory) {
    return SD_MMC.remove(clean.c_str());
  }

  File dir = SD_MMC.open(clean.c_str(), FILE_READ);
  if (!dir) {
    return false;
  }

  File entry = dir.openNextFile();
  while (entry) {
    String childPath = joinStorageManagerPath(clean, pathBasename(String(entry.name())));
    bool childIsDirectory = entry.isDirectory();
    entry.close();

    bool childRemoved = false;
    if (childIsDirectory) {
      childRemoved = removeStoragePathRecursive(childPath);
    } else {
      childRemoved = SD_MMC.remove(childPath.c_str());
    }

    if (!childRemoved) {
      dir.close();
      return false;
    }

    entry = dir.openNextFile();
  }

  dir.close();
  return SD_MMC.rmdir(clean.c_str());
}

void fillFileRoller(void);

static lv_obj_t * gStorageManagerNewFolderTextArea = NULL;
static lv_obj_t * gStorageManagerNewFolderHookedKeyboard = NULL;

extern "C" void storageManagerNewFolderData(lv_event_t * e)
{
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) {
    return;
  }

  if (uic_KeyboardFolder == NULL) {
    return;
  }

  if (gStorageManagerNewFolderTextArea != NULL && !lv_obj_is_valid(gStorageManagerNewFolderTextArea)) {
    gStorageManagerNewFolderTextArea = NULL;
  }

  if (gStorageManagerNewFolderTextArea == NULL) {
    lv_obj_t * parent = NULL;

    if (uic_FileRollerFileManager != NULL) {
      parent = lv_obj_get_parent(uic_FileRollerFileManager);
    } else if (uic_KeyboardFolder != NULL) {
      parent = lv_obj_get_parent(uic_KeyboardFolder);
    }

    if (parent == NULL) {
      return;
    }

    gStorageManagerNewFolderTextArea = lv_textarea_create(parent);
    lv_obj_set_width(gStorageManagerNewFolderTextArea, 1);
    lv_obj_set_height(gStorageManagerNewFolderTextArea, 1);
    lv_obj_add_flag(gStorageManagerNewFolderTextArea, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(gStorageManagerNewFolderTextArea, LV_OBJ_FLAG_SCROLLABLE);
    lv_textarea_set_one_line(gStorageManagerNewFolderTextArea, true);
    lv_textarea_set_text(gStorageManagerNewFolderTextArea, "");

    lv_obj_add_event_cb(
      gStorageManagerNewFolderTextArea,
      +[](lv_event_t * taEvent) {
        if (lv_event_get_code(taEvent) != LV_EVENT_VALUE_CHANGED) {
          return;
        }

        if (gStorageManagerNewFolderTextArea == NULL) {
          return;
        }

        String draft = lv_textarea_get_text(gStorageManagerNewFolderTextArea);
        draft.trim();
        draft.replace("\r", "");
        draft.replace("\n", "");
        draft.replace("/", "_");
        while (draft.endsWith("/")) {
          draft.remove(draft.length() - 1);
        }

        gStorageManagerNewFolderDraft = draft;
        fillFileRoller();
      },
      LV_EVENT_VALUE_CHANGED,
      NULL
    );
  }

  if (uic_KeyboardFolder != NULL && uic_KeyboardFolder != gStorageManagerNewFolderHookedKeyboard) {
    lv_obj_add_event_cb(
      uic_KeyboardFolder,
      +[](lv_event_t * keyboardEvent) {
        lv_event_code_t code = lv_event_get_code(keyboardEvent);

        if (code == LV_EVENT_READY) {
          if (gStorageManagerNewFolderTextArea != NULL) {
            String folderName = lv_textarea_get_text(gStorageManagerNewFolderTextArea);
            folderName.trim();
            folderName.replace("\r", "");
            folderName.replace("\n", "");
            folderName.replace("/", "_");
            while (folderName.endsWith("/")) {
              folderName.remove(folderName.length() - 1);
            }

            if (sd_ok && folderName.length() > 0) {
              String path = joinStorageManagerPath(gStorageManagerCurrentDir, folderName);
              if (!SD_MMC.exists(path.c_str())) {
                if (SD_MMC.mkdir(path.c_str())) {
                  Serial.println("Ordner erstellt: " + path);
                } else {
                  Serial.println("Ordner konnte nicht erstellt werden: " + path);
                }
              } else {
                Serial.println("Ordner existiert bereits: " + path);
              }
            }

            lv_textarea_set_text(gStorageManagerNewFolderTextArea, "");
          }

          gStorageManagerNewFolderDraft = "";
          fillFileRoller();
          updateSDUIData();

          if (uic_KeyboardFolder != NULL) {
            lv_keyboard_set_textarea(uic_KeyboardFolder, NULL);
            lv_obj_add_flag(uic_KeyboardFolder, LV_OBJ_FLAG_HIDDEN);
          }
        }

        if (code == LV_EVENT_CANCEL) {
          gStorageManagerNewFolderDraft = "";

          if (gStorageManagerNewFolderTextArea != NULL) {
            lv_textarea_set_text(gStorageManagerNewFolderTextArea, "");
          }

          fillFileRoller();

          if (uic_KeyboardFolder != NULL) {
            lv_keyboard_set_textarea(uic_KeyboardFolder, NULL);
            lv_obj_add_flag(uic_KeyboardFolder, LV_OBJ_FLAG_HIDDEN);
          }
        }
      },
      LV_EVENT_ALL,
      NULL
    );
    gStorageManagerNewFolderHookedKeyboard = uic_KeyboardFolder;
  }

  if (gStorageManagerNewFolderTextArea == NULL) {
    return;
  }

  lv_textarea_set_text(gStorageManagerNewFolderTextArea, "");
  gStorageManagerNewFolderDraft = "";
  lv_keyboard_set_textarea(uic_KeyboardFolder, gStorageManagerNewFolderTextArea);
  lv_obj_clear_flag(uic_KeyboardFolder, LV_OBJ_FLAG_HIDDEN);
  fos_usb_keyboard_focus(gStorageManagerNewFolderTextArea, uic_KeyboardFolder);
}

/* =========================================================
   FILE ROLLER FUNKTIONEN
   ========================================================= */
extern "C" void StartStorageManager_Data(lv_event_t * e)
{
  fillFileRoller();
  updateSDUIData();
}

void fillFileRoller()
{
  if (uic_FileRollerFileManager == NULL) return;

  if (!sd_ok) {
    lv_roller_set_options(uic_FileRollerFileManager, "SD Fehler", LV_ROLLER_MODE_NORMAL);
    return;
  }

  if (gStorageManagerCurrentDir.length() == 0) {
    gStorageManagerCurrentDir = "/";
  }

  File dir = SD_MMC.open(gStorageManagerCurrentDir.c_str());
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    gStorageManagerCurrentDir = "/";
    dir = SD_MMC.open(gStorageManagerCurrentDir.c_str());
  }

  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    lv_roller_set_options(uic_FileRollerFileManager, "Ordner nicht verfügbar", LV_ROLLER_MODE_NORMAL);
    return;
  }

  String folders = "";
  String files = "";

  if (gStorageManagerCurrentDir != "/") {
    folders += "..\n";
  }

  File entry = dir.openNextFile();
  while (entry) {
    String name = pathBasename(String(entry.name()));
    name.trim();

    if (name.length() > 0) {
      if (entry.isDirectory()) {
        folders += name;
        folders += "/\n";
      } else {
        files += name;
        files += "\n";
      }
    }

    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();

  String rollerText = folders + files;
  if (rollerText.length() == 0) {
    rollerText = "(Leer)";
  } else if (rollerText.endsWith("\n")) {
    rollerText.remove(rollerText.length() - 1);
  }

  if (gStorageManagerNewFolderDraft.length() > 0) {
    String draftLine = gStorageManagerNewFolderDraft;
    if (!draftLine.endsWith("/")) {
      draftLine += "/";
    }

    if (rollerText == "(Leer)") {
      rollerText = draftLine;
    } else {
      rollerText += "\n";
      rollerText += draftLine;
    }
  }

  lv_roller_set_options(uic_FileRollerFileManager, rollerText.c_str(), LV_ROLLER_MODE_NORMAL);

  uint16_t selectedIndex = 0;
  if (gStorageManagerNewFolderDraft.length() > 0) {
    uint16_t lineCount = 1;
    for (uint16_t i = 0; i < rollerText.length(); i++) {
      if (rollerText.charAt(i) == '\n') {
        lineCount++;
      }
    }
    selectedIndex = lineCount > 0 ? (uint16_t)(lineCount - 1) : 0;
  }

  lv_roller_set_selected(uic_FileRollerFileManager, selectedIndex, LV_ANIM_OFF);
}

String getSelectedFileFromRoller()
{
  char buf[128];
  lv_roller_get_selected_str(
    uic_FileRollerFileManager,
    buf,
    sizeof(buf)
  );
  return String(buf);
}

extern "C" void deleteSelectedFile(void)
{
  if (!sd_ok) return;

  String selected = getSelectedFileFromRoller();
  selected.trim();
  if (selected.length() == 0 || selected == "(Leer)" || selected == "..") return;

  bool selectedIsDirectory = selected.endsWith("/");
  if (selectedIsDirectory) {
    selected.remove(selected.length() - 1);
  }

  String path = joinStorageManagerPath(gStorageManagerCurrentDir, selected);

  if (!SD_MMC.exists(path)) {
    Serial.println("Datei nicht gefunden: " + path);
    return;
  }

  if (isProtectedStoragePath(path)) {
    Serial.println("Geschuetzter Pfad, nicht geloescht: " + path);
    return;
  }

  if (removeStoragePathRecursive(path)) {
    if (selectedIsDirectory) {
      Serial.println("Ordner geloescht: " + path);
    } else {
      Serial.println("Datei geloescht: " + path);
    }
  } else {
    Serial.println("Loeschen fehlgeschlagen: " + path);
  }

  fillFileRoller();
  updateSDUIData();
}

extern "C" void StorageManagerSelect_Data(lv_event_t * e)
{
  (void)e;
  if (!sd_ok) return;

  String selected = getSelectedFileFromRoller();
  selected.trim();
  if (selected.length() == 0 || selected == "(Leer)") return;

  if (selected == "..") {
    gStorageManagerCurrentDir = getStorageManagerParentPath(gStorageManagerCurrentDir);
    fillFileRoller();
    return;
  }

  if (!selected.endsWith("/")) {
    return;
  }

  selected.remove(selected.length() - 1);
  if (selected.length() == 0) return;

  String nextPath = joinStorageManagerPath(gStorageManagerCurrentDir, selected);
  File dir = SD_MMC.open(nextPath.c_str());
  if (!dir) return;

  bool canEnter = dir.isDirectory();
  dir.close();
  if (!canEnter) return;

  gStorageManagerCurrentDir = nextPath;
  fillFileRoller();
}

extern "C" void ResetStorageManagerToRoot_Data(void)
{
  gStorageManagerCurrentDir = "/";
  fillFileRoller();
  lv_roller_set_options(uic_FileRollerFileManager, "", LV_ROLLER_MODE_NORMAL);
}


/* ================= USB-A KEYBOARD SETTINGS ================= */
static void usbKeyboardGoHome() {
  gPendingAppOpen = -1;
  if (lv_screen_active() == ui_ScreenHome) return;
  if (lv_screen_active() == ui_ScreenStorageManager) {
    // Cancel a folder draft, never accept or delete anything on Home.
    if (uic_KeyboardFolder && !lv_obj_has_flag(uic_KeyboardFolder, LV_OBJ_FLAG_HIDDEN))
      lv_obj_send_event(uic_KeyboardFolder, LV_EVENT_CANCEL, nullptr);
    if (uic_ContainerReallyDelete) lv_obj_add_flag(uic_ContainerReallyDelete, LV_OBJ_FLAG_HIDDEN);
    ResetStorageManagerToRoot_Data();
  }
  if (lv_screen_active() == ui_AppContent) {
    // Exactly the normal Menu button path, including app.close and audio cleanup.
    lv_obj_send_event(ui_HomeButton3, LV_EVENT_CLICKED, nullptr);
  } else {
    _ui_screen_change(&ui_ScreenHome, LV_SCR_LOAD_ANIM_NONE, 0, 0, &ui_ScreenHome_screen_init);
  }
}
static void usbModeNotice(const char *message) {
  Serial.printf("[USB] %s\n", message);
  lv_obj_t *box = lv_msgbox_create(nullptr);
  lv_obj_set_width(box, 650);
  lv_msgbox_add_title(box, "USB connection");
  lv_msgbox_add_text(box, message);
  lv_msgbox_add_close_button(box);
}
static void syncUsbKeyboardUi() {
  if (!uic_KeyboardSwitch || !uic_KeyboardSelectorDropdown) return;
  const bool enabled = fos_usb_keyboard_enabled();
  if (enabled) {
    lv_obj_add_state(uic_KeyboardSwitch, LV_STATE_CHECKED);
    lv_obj_remove_flag(uic_KeyboardSelectorDropdown, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_remove_state(uic_KeyboardSwitch, LV_STATE_CHECKED);
    lv_obj_add_flag(uic_KeyboardSelectorDropdown, LV_OBJ_FLAG_HIDDEN);
  }
  lv_dropdown_set_selected(uic_KeyboardSelectorDropdown, fos_usb_keyboard_layout());
}
static void usbKeyboardSwitchEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  const bool enabled = lv_obj_has_state(uic_KeyboardSwitch, LV_STATE_CHECKED);
  if (enabled && (fos_usb_storage_enabled() || (ui_USBStorageSwitch && lv_obj_has_state(ui_USBStorageSwitch, LV_STATE_CHECKED)))) {
    usbModeNotice("Disable USB storage and save Connections first. USB-A can use only one mode at a time.");
  } else if (!fos_usb_keyboard_set_enabled(enabled)) {
    usbModeNotice("Could not save USB keyboard setting.");
  } else if (enabled && fos_usb_storage_controller_used()) {
    usbModeNotice("Keyboard mode is saved. Restart the display to change the USB-A port to host mode.");
  } else if (!enabled) {
    gUsbKeyboardStartAttempted = false;
  }
  syncUsbKeyboardUi();
}
static void usbKeyboardLayoutEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  if (!fos_usb_keyboard_set_layout(static_cast<byte>(lv_dropdown_get_selected(uic_KeyboardSelectorDropdown)))) {
    syncUsbKeyboardUi(); usbModeNotice("Could not save keyboard layout.");
  }
}
static void usbStorageSwitchEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
  if (fos_usb_keyboard_enabled() && lv_obj_has_state(ui_USBStorageSwitch, LV_STATE_CHECKED)) {
    lv_obj_remove_state(ui_USBStorageSwitch, LV_STATE_CHECKED);
    usbModeNotice("Disable the USB keyboard before enabling USB storage.");
  }
}

/* ================= USB SD OWNERSHIP ================= */
static lv_obj_t *gUsbOverlay;
static lv_obj_t *gUsbStatus;
static bool gUsbOverlayVisible;
static uint32_t gUsbLastRefresh;

static bool canGiveSdToUsb() {
  // These workers may still hold SD files. Let them complete before unmounting.
  return !wifiConnecting && !OTARecovery_IsNetworkBusy() && !AppStoreStorageBusy();
}
static void prepareSdForUsb() {
  // Use the existing complete unload path: it also cancels native app timers
  // and clears their object pointers before the application loop resumes.
  UnloadApp_Data(nullptr);
  if (gAudioReady) audio.stopSong();
  sd_ok = false;
}
static void returnedSdFromUsb(bool mounted) {
  sd_ok = mounted;
  // All old objects/paths may refer to files changed on the computer. Rebuild
  // the launcher from a fresh mount, rather than resuming an old app's files.
  lv_scr_load(uic_ScreenHome);
  StartAppLauncher_Data(nullptr);
  if (ui_USBStorageSwitch) {
    if (fos_usb_storage_enabled()) lv_obj_add_state(ui_USBStorageSwitch, LV_STATE_CHECKED);
    else lv_obj_remove_state(ui_USBStorageSwitch, LV_STATE_CHECKED);
  }
}
static void disableUsbStorage(lv_event_t *event) {
  (void)event;
  // Poll performs the detach and waits for any in-flight sector callback.
  fos_usb_storage_set_enabled(false);
}
static void showUsbStorageStatus() {
  if (!gUsbOverlay) {
    gUsbOverlay = lv_obj_create(lv_layer_top());
    lv_obj_set_size(gUsbOverlay, 1024, 600);
    lv_obj_center(gUsbOverlay);
    lv_obj_remove_flag(gUsbOverlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(gUsbOverlay, lv_color_hex(0x101418), 0);
    lv_obj_set_style_bg_opa(gUsbOverlay, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(gUsbOverlay, lv_color_hex(0xFFFFFF), 0);
    lv_obj_t *title = lv_label_create(gUsbOverlay);
    lv_label_set_text(title, "USB Storage");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 65);
    gUsbStatus = lv_label_create(gUsbOverlay);
    lv_obj_set_width(gUsbStatus, 880);
    lv_obj_set_style_text_align(gUsbStatus, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(gUsbStatus, LV_ALIGN_CENTER, 0, -20);
    lv_obj_t *button = lv_button_create(gUsbOverlay);
    lv_obj_set_size(button, 360, 60);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -65);
    lv_obj_add_event_cb(button, disableUsbStorage, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, "Disable USB storage");
    lv_obj_center(label);
  }
  if (!gUsbOverlayVisible) {
    lv_obj_remove_flag(gUsbOverlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(gUsbOverlay);
    gUsbOverlayVisible = true;
  }
  lv_label_set_text(gUsbStatus, fos_usb_storage_active()
      ? "SD card is in use by the computer.\nLocal file access is paused.\n\nEject the drive on the computer before disconnecting\nor disabling USB storage."
      : "Waiting for active fOS operations to finish ...\n\nThe computer will receive the SD card shortly.");
  // Run only input and drawing, never application timers while the host owns
  // the card. The overlay intercepts all touch events over the local UI.
  for (lv_indev_t *input = lv_indev_get_next(nullptr); input;
       input = lv_indev_get_next(input)) lv_indev_read(input);
  if (millis() - gUsbLastRefresh >= 30U) {
    lv_refr_now(nullptr);
    gUsbLastRefresh = millis();
  }
}

// A deliberate VBAT sleep is separate from the ordinary GPIO52 display sleep.
// Hold the onboard BOOT key 3 s, release, then press BOOT again to wake.
static void handleRtcBackupButton() {
  static bool pressed, pending;
  static uint32_t pressedAt;
  if (digitalRead(0) == LOW) {
    if (!pressed) { pressed = true; pressedAt = millis(); }
    if (!pending && millis() - pressedAt >= 3000) {
      pending = true;
      Serial.println("[RTC] BOOT long press: release to request battery backup sleep.");
    }
    return;
  }
  pressed = false;
  if (!pending) return;
  pending = false;
  if (fos_usb_storage_blocking() || wifiConnecting || OTARecovery_IsBusy() ||
      OTARecovery_IsNetworkBusy() || AppStoreStorageBusy()) {
    Serial.println("[RTC] Backup sleep cancelled: USB, Wi-Fi or update busy; retry when idle.");
    return;
  }
  if (!fos_rtc_prepare_backup_sleep()) return;
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  gpio_pullup_en(GPIO_NUM_0);
  gpio_pulldown_dis(GPIO_NUM_0);
  const esp_err_t wake = esp_deep_sleep_enable_gpio_wakeup(1ULL << 0, ESP_GPIO_WAKEUP_GPIO_LOW);
  if (wake != ESP_OK) {
    Serial.printf("[RTC] Backup sleep cancelled: BOOT wake setup failed (%d).\n", int(wake));
    return;
  }
  UnloadApp_Data(nullptr);
  if (gAudioReady) audio.stopSong();
  WiFi.disconnect(true);
  if (sd_ok) SD_MMC.end();
  sd_ok = false;
  setDisplayPower(false);
  Serial.println("[RTC] Entering VBAT deep sleep. Remove main power now; restore power before pressing BOOT. GPIO52 cannot wake deep sleep.");
  Serial.flush();
  esp_deep_sleep_start();
}

/* ================= SETUP ================= */
void setup()
{
  Serial.begin(115200);
  fos_rtc_begin();
  Serial.println("[FAPP-KB2] Firmware contains keyboard loader v2");
  Serial.printf(
    "Boot diagnostics: reset=%d wake=%d\n",
    static_cast<int>(esp_reset_reason()),
    static_cast<int>(esp_sleep_get_wakeup_cause())
  );
  setupSleepButton();
  pinMode(0, INPUT_PULLUP); // on-board BOOT, deliberate RTC battery backup sleep

  /* ================= DISPLAY ================= */
  if (!psramFound()) { Serial.println("[FATAL] Enable PSRAM."); while(true) delay(1000); }
  board_display_begin();
  lv_init();
  buf1 = static_cast<uint16_t *>(heap_caps_malloc(LVGL_DRAW_BUFFER_PIXELS * 2U,
    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!buf1) { Serial.println("[FATAL] LVGL buffer allocation failed."); while(true) delay(1000); }
  gDisplay = lv_display_create(1024, 600);
  lv_display_set_color_format(gDisplay, LV_COLOR_FORMAT_RGB565);
  lv_display_set_flush_cb(gDisplay, board_display_flush);
  lv_display_set_buffers(gDisplay, buf1, nullptr, LVGL_DRAW_BUFFER_PIXELS * 2U, LV_DISPLAY_RENDER_MODE_PARTIAL);
  board_touch_begin(gDisplay);
  board_network_prepare();
  last_tick = millis();

  /* ================= UI INIT ================= */
  ui_init();
  fos_usb_storage_begin({canGiveSdToUsb, prepareSdForUsb, returnedSdFromUsb});
  fos_usb_keyboard_begin();
  // In case of conflicting legacy/NVS state, storage wins; never claim both roles.
  if (fos_usb_storage_enabled() && fos_usb_keyboard_enabled()) fos_usb_keyboard_set_enabled(false);
  syncUsbKeyboardUi();
  lv_obj_add_event_cb(uic_KeyboardSwitch, usbKeyboardSwitchEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(uic_KeyboardSelectorDropdown, usbKeyboardLayoutEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(ui_USBStorageSwitch, usbStorageSwitchEvent, LV_EVENT_VALUE_CHANGED, nullptr);
  if (ui_USBStorageSwitch) {
    if (fos_usb_storage_enabled()) lv_obj_add_state(ui_USBStorageSwitch, LV_STATE_CHECKED);
    else lv_obj_remove_state(ui_USBStorageSwitch, LV_STATE_CHECKED);
  }
  board_display_brightness(255);
  lv_obj_add_event_cb(ui_ButtonInstallUpdate, OTARecovery_InstallUpdateEvent, LV_EVENT_CLICKED, nullptr);
  if (ui_LabelSoftwareInformationData != NULL) {
    String softwareInfo = "fOS version:\n";
    softwareInfo += FOSVersion::kString;
    softwareInfo += "\nDeveloper: \nDevMicroCore";
    lv_label_set_text(ui_LabelSoftwareInformationData, softwareInfo.c_str());
  }
  OTARecovery_Init();
  lv_scr_load(uic_ScreenHome);
  setupTimeZoneRoller();
  updateClockUI();

  /* ================= BOOT OVERLAY EIN ================= */
  lv_obj_move_foreground(uic_BootOverlay);
  lv_obj_clear_flag(uic_BootOverlay, LV_OBJ_FLAG_HIDDEN);
  lv_timer_handler();
  delay(20);

  /* ================= BOOT PROGRESS ================= */
bootProgress(5,  "Start system");
bootProgress(10, "Initialize display");

bootProgress(15, "Initialize SD card");
initSD();
gFAppLoader.begin(SD_MMC);
loadSavedTimeZone();
loadSavedBrightness();
loadAndApplyDisplayTheme(); 
updateClockUI();
StartAppLauncher_Data(NULL);


bootProgress(60, "Initialize WiFi");
loadWifiEnabledState();
applyWifiBootUiState();
if (gWifiEnabled) {
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.mode(WIFI_STA);
  reconnectWifi();
} else {
  WiFi.mode(WIFI_OFF);
}

/* ================= AUDIO INIT ================= */
bootProgress(70, "Initialize Audio");
Audio::audio_info_callback = audioEvent;
if (audio.setPinout(12, 10, 9, 13)) {
  audio.setOutputSampleRate(Audio::SR_48000);
  audio.forceMono(true);
  gAudioReady = board_audio_codec_begin();
}
if (!gAudioReady) {
  Serial.println("[AUDIO] ES8311/I2S startup failed; check Serial diagnostics.");
}
audio.setVolume(21); // Software volume 0..21; codec output is configured separately.

bootProgress(95, "Start user interface");
bootProgress(100, "Finished");
delay(500);

lv_obj_add_flag(uic_BootOverlay, LV_OBJ_FLAG_HIDDEN);
updateClockUI();


}


/* ================= LOOP ================= */
void loop()
{
  uint32_t now = millis();
  fos_rtc_poll();
  handleRtcBackupButton();
  // TinyUSB cannot release its HS PHY merely by disconnecting. Keep the two
  // roles exclusive for this boot and require a restart only when changing roles.
  if (fos_usb_keyboard_enabled() && !fos_usb_storage_enabled() &&
      !fos_usb_storage_controller_used() && !gUsbKeyboardStartAttempted &&
      !OTARecovery_IsBusy() && !gDisplaySuspended) {
    gUsbKeyboardStartAttempted = true;
    if (!fos_usb_keyboard_start()) {
      fos_usb_keyboard_set_enabled(false); syncUsbKeyboardUi();
      usbModeNotice("USB keyboard host could not start. See the serial log; restart if necessary.");
    }
  }
  if (!fos_usb_keyboard_host_reserved()) fos_usb_storage_poll();
  if (fos_usb_keyboard_poll(!gDisplaySuspended && !OTARecovery_IsBusy() && !fos_usb_storage_blocking() && !fos_usb_storage_enabled()))
    usbKeyboardGoHome();
  if (fos_usb_storage_blocking()) {
    if (now - last_tick >= 5) {
      lv_tick_inc(now - last_tick);
      last_tick = now;
    }
    if (gDisplaySuspended) setDisplayPower(true);
    showUsbStorageStatus();
    // Confirm a stable OTA boot even when the SD card is owned by USB.
    OTARecovery_BootTick();
    // Finish an already-running OTA transaction before claiming the card.
    if (!fos_usb_storage_active() && OTARecovery_IsBusy()) OTARecovery_Tick();
    delay(5);
    return;
  }
  if (gUsbOverlayVisible) {
    lv_obj_add_flag(gUsbOverlay, LV_OBJ_FLAG_HIDDEN);
    gUsbOverlayVisible = false;
  }
  if (now - last_tick >= 5) {
    lv_tick_inc(now - last_tick);
    last_tick = now;
    // UI timers can open the SD card. Pause them while the OTA worker owns
    // the update file; OTARecovery_Tick below still updates progress state.
    if (!gDisplaySuspended && !OTARecovery_IsBusy()) {
      gFAppKeyboards.update();
      lv_timer_handler();
    }
  }

  handleSleepButton();

  OTARecovery_Tick();
  const bool otaBusy = OTARecovery_IsBusy();

  if (otaBusy) {
    // LVGL's regular timer handler can run callbacks that access SD_MMC. Keep it
    // paused during OTA, but redraw the progress bar explicitly. lv_refr_now
    // refreshes invalidated areas without invoking the other LVGL timers.
    static uint32_t lastOtaRedrawMs = 0;
    if (!gDisplaySuspended && (uint32_t)(millis() - lastOtaRedrawMs) >= 80U) {
      lv_refr_now(nullptr);
      lastOtaRedrawMs = millis();
    }
    delay(5);
    return;
  }

  if (gDisplaySuspended && gSleepAfterBusy && !hasUninterruptibleProcess()) {
    gSleepAfterBusy = false;
    enterButtonSleep(false);
    return;
  }

  if (gDisplaySuspended && !hasUninterruptibleProcess()) {
    delay(50);
    return;
  }

  // Process queued Home-screen launch OUTSIDE the LVGL event callback.
  // LVGL callbacks now stay lightweight and stack usage is bounded.
  if (gPendingAppOpen >= 0) {
    const int16_t appToOpen = gPendingAppOpen;
    gPendingAppOpen = -1;
    if (appToOpen < gLauncherAppCount) {
      Serial.printf("[FAPP] Launching app %d; loop stack minimum free=%u bytes\n",
        static_cast<int>(appToOpen), static_cast<unsigned int>(uxTaskGetStackHighWaterMark(NULL)));
      showAppContentForIndex(appToOpen);
      Serial.printf("[FAPP] App launch finished; loop stack minimum free=%u bytes\n",
        static_cast<unsigned int>(uxTaskGetStackHighWaterMark(NULL)));
    }
  }

  if (gFAppRuntime.isActive()) {
    if (millis() - gFAppLastTimerMs >= gFAppTimerIntervalMs) {
      gFAppLastTimerMs = millis();
      gFAppRuntime.notifyTimer();
    }
    gFAppRuntime.update(256, 4000);
    gFAppKeyboards.update();
  }
  if (gFAppRestartPending) {
    Serial.println("[FAPP] Controlled system restart requested.");
    Serial.flush();
    delay(25);
    esp_restart();
    return;
  }
  if (gFAppRuntime.state() == FAppRuntimeState::Faulted && !gFAppErrorShown) {
    gFAppErrorShown = true;
    gFAppEventBridge.clear();
    Serial.printf("[FAPP] Runtime stopped: %s.\n", gFAppRuntime.errorMessage());
    if (uic_AppContentArea != NULL) {
      lv_obj_t * errorLabel = lv_label_create(uic_AppContentArea);
      String message = "fScript wurde sicher beendet:\n";
      message += gFAppRuntime.errorMessage();
      lv_label_set_text(errorLabel, message.c_str());
      lv_obj_set_width(errorLabel, lv_pct(90));
      lv_label_set_long_mode(errorLabel, LV_LABEL_LONG_WRAP);
      lv_obj_align(errorLabel, LV_ALIGN_BOTTOM_MID, 0, -12);
      lv_obj_set_style_text_color(errorLabel, lv_color_hex(0xFF7070), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
  }

  // alle 30 Sekunden Wi-Fi prüfen (non-blocking Reconnect)
  if (gWifiEnabled && millis() - lastReconnectAttempt > WIFI_RECONNECT_INTERVAL_MS) {

    lastReconnectAttempt = millis();

    if (WiFi.status() != WL_CONNECTED) {

      Serial.println("WLAN verloren → suche neu...");
      reconnectWifi();
    }
  }

  static unsigned long lastWifiCheck = 0;
  if (millis() - lastWifiCheck > 2000) {   // alle 2 Sekunden
    lastWifiCheck = millis();
    updateWifiIcon();
  }

  if (millis() - lastClockUiUpdate > 1000) {
    lastClockUiUpdate = millis();
    requestNtpSync(false);
    updateClockUI();
  }

  // Shared audio service for fScript apps (Radio, Clock, etc.).
  if (gAudioReady) audio.loop();

  delay(5);
}
