/*
 * nokia_device.c - com.nokia.mid.ui.DeviceControl: vibration and lights. The arguments are checked as the Nokia UI API
 * does; a PC has neither device, so the calls do nothing else. A gamepad rumble would start in startVibra and stop in
 * stopVibra. Source: Nokia UI API 1.1, DeviceControl. Reliability: certain.
 */
#include "jl.h"

void com_nokia_mid_ui_DeviceControl_startVibra__IJ(jint freq, jlong ms)
{
	if (freq < 0 || freq > 100 || ms < 0)
		rt_throw_new(&java_lang_IllegalArgumentException__class, "bad vibration parameters");
}

void com_nokia_mid_ui_DeviceControl_stopVibra__(void) {}

void com_nokia_mid_ui_DeviceControl_setLights__II(jint num, jint level)
{
	(void)num;
	if (level < 0 || level > 100)
		rt_throw_new(&java_lang_IllegalArgumentException__class, "bad light level");
}

RtClass com_nokia_mid_ui_DeviceControl__class = {.name = "com/nokia/mid/ui/DeviceControl", .super = &java_lang_Object__class,
	.flags = RT_ACC_PUBLIC | RT_ACC_FINAL, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};
