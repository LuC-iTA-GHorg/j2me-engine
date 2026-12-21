/*
 * nokia_device.c - com.nokia.mid.ui.DeviceControl: vibration and lights. Both validate their arguments as
 * the Nokia UI API does and then call the handler installed with device_set_vibra_handler /
 * device_set_lights_handler (device.h); with none installed (the default) they do nothing. The one place to
 * attach a gamepad rumble is device_set_vibra_handler.
 * Source: Nokia UI API 1.1, DeviceControl. Reliability: certain.
 *
 * codecheck: allow dead - temporary (2026-12-21): device_set_vibra_handler and device_set_lights_handler have no caller,
 * found when the rule came; listed in HANDOFF.md of the dev repositories, the cleanup session removes them and this line.
 */
#include "device.h"
#include "jl.h"

static DeviceVibraHandler vibra_handler;
static DeviceLightsHandler lights_handler;

void device_set_vibra_handler(DeviceVibraHandler handler) { vibra_handler = handler; }
void device_set_lights_handler(DeviceLightsHandler handler) { lights_handler = handler; }

void com_nokia_mid_ui_DeviceControl_startVibra__IJ(jint freq, jlong ms)
{
	if (freq < 0 || freq > 100 || ms < 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "bad vibration parameters");
		return;
	}
	if (vibra_handler)
		vibra_handler(freq, ms);
}

void com_nokia_mid_ui_DeviceControl_stopVibra__(void)
{
	if (vibra_handler)
		vibra_handler(0, 0);
}

void com_nokia_mid_ui_DeviceControl_setLights__II(jint num, jint level)
{
	if (level < 0 || level > 100) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "bad light level");
		return;
	}
	if (lights_handler)
		lights_handler(num, level);
}

RtClass com_nokia_mid_ui_DeviceControl__class = {.name = "com/nokia/mid/ui/DeviceControl", .super = &java_lang_Object__class,
	.flags = RT_ACC_PUBLIC | RT_ACC_FINAL, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};
