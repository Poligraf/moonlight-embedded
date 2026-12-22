/* Pandora DX build: no libevdev/libudev on the device's sysroot; all input comes through SDL.
 * These no-op definitions replace evdev.c / udev.c (same API as evdev.h / udev.h). */
#include "evdev.h"
#include "udev.h"

int evdev_gamepads = 0;

void evdev_create(const char* device, struct mapping* mappings, bool verbose, int rotate) {}
void evdev_loop() {}
void evdev_init(bool mouse_emulation_enabled) {}
void evdev_start() {}
void evdev_stop() {}
void evdev_map(char* device) {}
void evdev_rumble(unsigned short controller_id, unsigned short low_freq_motor, unsigned short high_freq_motor) {}
void udev_init(bool autoload, struct mapping* mappings, bool verbose, int rotate) {}
void udev_destroy() {}
