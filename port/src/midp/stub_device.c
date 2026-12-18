/*
 * stub_device.c - STUBS of com.nokia.mid.ui (FullCanvas, DeviceControl), javax.microedition.media (Manager,
 * Player, Control, VolumeControl, PlayerListener, MediaException) and javax.microedition.rms (RecordStore
 * and its exceptions). Sound and vibration do nothing; openRecordStore without create throws
 * RecordStoreNotFoundException (a first start), with create returns an empty store that keeps nothing.
 * To be replaced by the real MMAPI and RMS modules. Source: MIDP 2.0, MMAPI 1.1, Nokia UI API. Reliability: stub.
 */
#include "midp.h"

#define M(n, d, f) {n, d, (RtFn)f}
#define IFACE(M_, NAME) RtClass M_##__class = {.name = NAME, .flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT, \
	.size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE}

/* ---------------------------------------------------------------- Nokia UI */

void com_nokia_mid_ui_FullCanvas__init__(jref self) { (void)self; }
void com_nokia_mid_ui_DeviceControl_startVibra__IJ(jint freq, jlong ms) { (void)freq, (void)ms; }
void com_nokia_mid_ui_DeviceControl_stopVibra__(void) {}
void com_nokia_mid_ui_DeviceControl_setLights__II(jint n, jint level) { (void)n, (void)level; }

RtClass com_nokia_mid_ui_FullCanvas__class = {
	.name = "com/nokia/mid/ui/FullCanvas", .super = &javax_microedition_lcdui_Canvas__class, .flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT,
	.size = sizeof(struct com_nokia_mid_ui_FullCanvas), .init_state = RT_INIT_DONE,
};

RtClass com_nokia_mid_ui_DeviceControl__class = {.name = "com/nokia/mid/ui/DeviceControl", .super = &java_lang_Object__class,
	.flags = RT_ACC_PUBLIC | RT_ACC_FINAL, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};

/* ---------------------------------------------------------------- MMAPI */

IFACE(javax_microedition_media_Controllable, "javax/microedition/media/Controllable");
IFACE(javax_microedition_media_Control, "javax/microedition/media/Control");
IFACE(javax_microedition_media_PlayerListener, "javax/microedition/media/PlayerListener");
static RtClass *const player_ifaces[] = {&javax_microedition_media_Controllable__class};
RtClass javax_microedition_media_Player__class = {.name = "javax/microedition/media/Player",
	.interfaces = player_ifaces, .ninterfaces = 1, .flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT,
	.size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};
static RtClass *const volume_ifaces[] = {&javax_microedition_media_Control__class};
RtClass javax_microedition_media_control_VolumeControl__class = {.name = "javax/microedition/media/control/VolumeControl",
	.interfaces = volume_ifaces, .ninterfaces = 1, .flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT,
	.size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};
RT_EXCEPTION_CLASS(javax_microedition_media_MediaException, "javax/microedition/media/MediaException", java_lang_Exception)

struct stub_Player {
	struct java_lang_Object super;
	jref listener, volume;
	jint level;
};

extern RtClass stub_Player__class, stub_VolumeControl__class;
#define PL(o) ((struct stub_Player *)(o))

jref javax_microedition_media_Manager_createPlayer__Ljava_io_InputStream_2Ljava_lang_String_2(jref in, jref type)
{
	(void)type;
	return rt_nchk(in) ? NULL : rt_new(&stub_Player__class);
}

static void player_nop(jref self) { (void)self; }
static void player_listener(jref self, jref l) { PL(self)->listener = l; }
static jint player_state(jref self) { (void)self; return 300; /* PREFETCHED */ }

static jref player_control(jref self, jref name)
{
	(void)name;
	if (!PL(self)->volume)
		PL(self)->volume = rt_new(&stub_VolumeControl__class);
	return PL(self)->volume;
}

static jint volume_set(jref self, jint level) { (void)self; return level < 0 ? 0 : level > 100 ? 100 : level; }

static const RtMethod player_methods[] = {
	M("addPlayerListener", "(Ljavax/microedition/media/PlayerListener;)V", player_listener),
	M("getControl", "(Ljava/lang/String;)Ljavax/microedition/media/Control;", player_control),
	M("prefetch", "()V", player_nop), M("realize", "()V", player_nop), M("start", "()V", player_nop),
	M("stop", "()V", player_nop), M("close", "()V", player_nop), M("deallocate", "()V", player_nop),
	M("getState", "()I", player_state),
};
static const uint16_t player_refs[] = {offsetof(struct stub_Player, listener), offsetof(struct stub_Player, volume)};
static RtClass *const player_impl_ifaces[] = {&javax_microedition_media_Player__class};

RtClass stub_Player__class = {
	.name = "j2me/stub/Player", .super = &java_lang_Object__class, .interfaces = player_impl_ifaces, .ninterfaces = 1,
	.size = sizeof(struct stub_Player), .refs = player_refs, .nrefs = 2,
	.methods = player_methods, .nmethods = sizeof(player_methods) / sizeof(player_methods[0]), .init_state = RT_INIT_DONE,
};

static const RtMethod volume_methods[] = {M("setLevel", "(I)I", volume_set)};
static RtClass *const volume_impl_ifaces[] = {&javax_microedition_media_control_VolumeControl__class};

RtClass stub_VolumeControl__class = {
	.name = "j2me/stub/VolumeControl", .super = &java_lang_Object__class, .interfaces = volume_impl_ifaces, .ninterfaces = 1,
	.size = sizeof(struct java_lang_Object), .methods = volume_methods, .nmethods = 1, .init_state = RT_INIT_DONE,
};

RtClass javax_microedition_media_Manager__class = {.name = "javax/microedition/media/Manager", .super = &java_lang_Object__class,
	.flags = RT_ACC_PUBLIC, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};

/* ---------------------------------------------------------------- RMS */

RT_EXCEPTION_CLASS(javax_microedition_rms_RecordStoreException, "javax/microedition/rms/RecordStoreException", java_lang_Exception)
RT_EXCEPTION_CLASS(javax_microedition_rms_RecordStoreNotFoundException, "javax/microedition/rms/RecordStoreNotFoundException",
	javax_microedition_rms_RecordStoreException)
RT_EXCEPTION_CLASS(javax_microedition_rms_InvalidRecordIDException, "javax/microedition/rms/InvalidRecordIDException",
	javax_microedition_rms_RecordStoreException)

struct javax_microedition_rms_RecordStore {
	struct java_lang_Object super;
	jint next_id;
};

extern RtClass javax_microedition_rms_RecordStore__class;

jref javax_microedition_rms_RecordStore_openRecordStore__Ljava_lang_String_2Z(jref name, jint create)
{
	if (rt_nchk(name))
		return NULL;
	if (!create) {
		rt_throw_new(&javax_microedition_rms_RecordStoreNotFoundException__class, "stub: no record stores");
		return NULL;
	}
	jref rs = rt_new(&javax_microedition_rms_RecordStore__class);
	((struct javax_microedition_rms_RecordStore *)rs)->next_id = 1;
	return rs;
}

void javax_microedition_rms_RecordStore_deleteRecordStore__Ljava_lang_String_2(jref name)
{
	if (!rt_nchk(name))
		rt_throw_new(&javax_microedition_rms_RecordStoreNotFoundException__class, "stub: no record stores");
}

static jint rs_add(jref self, jref data, jint off, jint n)
{
	(void)data, (void)off, (void)n;
	return ((struct javax_microedition_rms_RecordStore *)self)->next_id++;
}

static jref rs_get(jref self, jint id)
{
	(void)self, (void)id;
	rt_throw_new(&javax_microedition_rms_InvalidRecordIDException__class, "stub: records are not kept");
	return NULL;
}

static jint rs_count(jref self) { (void)self; return 0; }
static void rs_close(jref self) { (void)self; }

static const RtMethod rs_methods[] = {
	M("addRecord", "([BII)I", rs_add), M("getRecord", "(I)[B", rs_get),
	M("getNumRecords", "()I", rs_count), M("closeRecordStore", "()V", rs_close),
};

RtClass javax_microedition_rms_RecordStore__class = {
	.name = "javax/microedition/rms/RecordStore", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_rms_RecordStore), .methods = rs_methods, .nmethods = 4, .init_state = RT_INIT_DONE,
};
