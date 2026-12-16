SET(SOURCES components/ui_comp_button1.c
    components/ui_comp_switch.c
    components/ui_comp.c
    screens/ui_ScreenHome.c
    screens/ui_ScreenSettings.c
    screens/ui_ScreenStorageManager.c
    screens/ui_Update.c
    screens/ui_AppContent.c
    ui_theme_manager.c
    ui_themes.c
    ui.c
    components/ui_comp_hook.c
    ui_helpers.c
    ui_events.c
    images/ui_img_settings_125x125_png.c
    images/ui_img_wi_fi_png.c
    images/ui_img_fos_256x256_png.c)

add_library(ui ${SOURCES})
