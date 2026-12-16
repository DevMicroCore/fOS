# Photos 1.0.0 (fOS 4.2.0)

One fScript application, one compiled `main.fapp`, shared by CrowPanel ESP32-S3 and Waveshare ESP32-P4. Flash the matching **updated source build** first; older 4.2.0 builds do not implement these APIs. Install `apps/photos` as `/apps/photos` on the SD card, or publish the staged repository and install via AppStore. AppStore updates retain `/apps/photos/appdata`. The app creates that directory on first launch. Do not copy a new empty directory over existing user data.

## Operation

- CrowPanel opens the library directly. Waveshare offers Photo library or Live camera. Modes returns to this selection.
- Copy baseline JPEG (`.jpg`, `.jpeg`) or uncompressed 24/32-bit BMP files directly into `appdata`. Refresh rescans the directory. Navigation wraps; the slideshow advances every five seconds. Images are aspect-fitted with letterboxing. Directory order is the filesystem's enumeration order (not a sorted album). No recursive search, thumbnails, PNG, progressive JPEG or EXIF rotation.
- Waveshare Camera uses the native MIPI-CSI interface with the Arduino-ESP32 `ESP_Video` stack and the board's existing I2C bus, targeting the Waveshare LCD-7B OV5647 camera configuration. It is not a USB webcam driver. Preview is refreshed up to 10 times/s. Capture saves a native-resolution, uncompressed 24-bit BMP of the latest frame without overwriting an existing file. Missing camera or unavailable CSI support shows an error and Retry. A stalled driver dequeue may prevent camera-worker cleanup until reboot; hardware validation is required. 
- The gallery decoder uses the existing RGB565 PSRAM canvas, an 8 KiB JPEG workspace or a BMP row buffer, not a second full decoded photograph. No camera driver is built into CrowPanel. Camera buffers and its task are allocated only on request on Waveshare. Actual firmware size and available OTA flash margin have not been measured on the target toolchain.

## General fScript API additions

All calls use the existing path resolver and permission policy. `/system` remains protected. These are reusable APIs, not Photos-specific commands.

| Signature | Return | Permission / behavior |
| --- | --- | --- |
| `device_model()` | string | `crowpanel-s3` or `waveshare-p4` |
| `file_count(path, extensions)` | integer | storage.read; count matching direct files |
| `file_at(path, extensions, index)` | string | storage.read; zero-based basename, empty if absent |
| `file_mkdir(path)` | boolean | storage.write; create directory or succeed if it already exists |
| `canvas.load_photo(path)` | boolean | ui + storage.read; aspect-fit JPEG/BMP |
| `canvas.camera_open()` | boolean | ui + camera; request asynchronous camera start |
| `canvas.camera_preview()` | integer | ui + camera; 1=frame rendered, 0=waiting, -1=unavailable/error |
| `canvas.camera_save(path)` | boolean | ui + camera + storage.write; save latest frame as BMP |
| `canvas.camera_close()` | boolean | ui + camera; stop camera asynchronously |

`extensions` is a comma-separated case-insensitive list such as `"jpg,jpeg,bmp"`. Camera methods are available in the language on both devices; on CrowPanel they return false or -1 without linking a camera driver. Runtime also requests camera cleanup when the app is unloaded. Add `"camera"` to the app manifest to use camera methods. No global SD rights are necessary for the Photos app.

## Developer preview

Build fosc/fosrun, then:

```sh
fosrun apps/photos/main.fapp --ui apps/photos/layout.ui --device waveshare-p4 --serve
fosrun apps/photos/main.fapp --ui apps/photos/layout.ui --device crowpanel-s3 --sd-root /path/to/sd --serve
```

The host runner maps the app directory to `/apps/run`; place sample photos in `/path/to/sd/apps/run/appdata`. The runner checks image file existence and simulates device selection; it does not display decoded photos, capture camera frames or write files. The actual decoder has separate LVGL9 host tests. Run `python tools/tests/test_photos_fscript.py` after building fosc/fosrun and `python tools/tests/photo_decoder/test.py` (Pillow and native C/C++ toolchain required). Full firmware builds and camera hardware tests are still required.

JPEG decoder: TJpgDec R0.03 (ChaN, 2021), copyright and redistribution terms retained in `src/fapp/photo_decoder/tjpgd.c` in each board source.
