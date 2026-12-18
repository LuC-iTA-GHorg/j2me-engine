/*
 * device.h - the points where the platform layer can attach real devices to com.nokia.mid.ui.DeviceControl.
 * By default vibration and lights do nothing. A port that wants a gamepad rumble or a screen brightness
 * installs a handler once at start-up. Reliability: certain (own design).
 */
#ifndef J2ME_DEVICE_H
#define J2ME_DEVICE_H

#include <stdint.h>

/* Vibration: freq 1..100 (percent of the intensity) for ms milliseconds; freq 0 or ms 0 stops it. Called on the game thread. */
typedef void (*DeviceVibraHandler)(int freq, int64_t ms);
/* Lights: num 0 is the screen backlight; level 0..100. */
typedef void (*DeviceLightsHandler)(int num, int level);

void device_set_vibra_handler(DeviceVibraHandler handler);
void device_set_lights_handler(DeviceLightsHandler handler);

#endif
