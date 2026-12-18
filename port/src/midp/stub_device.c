/*
 * stub_device.c - STUB of com.nokia.mid.ui.FullCanvas (the lcdui module takes it over). MMAPI is in
 * port/src/media/, RMS in port/src/rms/ and DeviceControl in port/src/device/.
 * Source: Nokia UI API. Reliability: stub.
 */
#include "midp.h"

void com_nokia_mid_ui_FullCanvas__init__(jref self) { (void)self; }

RtClass com_nokia_mid_ui_FullCanvas__class = {
	.name = "com/nokia/mid/ui/FullCanvas", .super = &javax_microedition_lcdui_Canvas__class, .flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT,
	.size = sizeof(struct com_nokia_mid_ui_FullCanvas), .init_state = RT_INIT_DONE,
};
