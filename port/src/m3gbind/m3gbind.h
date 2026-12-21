/*
 * m3gbind.h - the Java classes of javax.microedition.m3g (JSR-184) bound to the M3G module (port/src/m3g).
 *
 * Every Object3D of Java is a small wrapper around an M3GObject of the module. Objects of a loaded file belong to the
 * M3GFile: a hidden holder object (class m3g file holder) owns the file and an Object3D[] with one wrapper per
 * object, created on demand, so the same native object always gives the same Java object and the file is freed
 * by the GC only when no wrapper and no holder is reachable. Objects made with `new` (Camera, Background, CompositingMode) own
 * their native object and free it in the class finalizer. Transform is a plain 4x4 matrix.
 * Source: JSR-184 API (class hierarchy, methods); docs/M3G.md of the engine. Reliability: certain (own design).
 */
#ifndef J2ME_M3GBIND_H
#define J2ME_M3GBIND_H

#include "midp.h"
#include "m3g.h"

/* Layout shared by Object3D and all its subclasses (no game class extends them). */
struct javax_microedition_m3g_Object3D {
	struct java_lang_Object super;
	jref holder;     /* holder of the file the object comes from, or NULL for objects made by the API */
	jref link;       /* an object set by the API that this one points to (Appearance.setMaterial): kept alive */
	jref link_cm;    /* Appearance: the CompositingMode of setCompositingMode, kept alive the same way */
	M3GObject *obj;  /* native object; owned when holder is NULL */
};

struct javax_microedition_m3g_Transform {
	struct java_lang_Object super;
	M3GMatrix m;
};

struct javax_microedition_m3g_Graphics3D {
	struct java_lang_Object super;
	jref target;     /* bound Graphics, or NULL */
	jref camera;     /* current Camera: its native object must outlive the frame */
};

#define M3GB_OBJ(o) ((struct javax_microedition_m3g_Object3D *)(o))
#define M3GB_NATIVE(o) (M3GB_OBJ(o)->obj)
#define M3GB_MAT(o) (&((struct javax_microedition_m3g_Transform *)(o))->m)

extern RtClass javax_microedition_m3g_Object3D__class, javax_microedition_m3g_Transformable__class;
extern RtClass javax_microedition_m3g_Node__class, javax_microedition_m3g_Group__class, javax_microedition_m3g_World__class;
extern RtClass javax_microedition_m3g_Mesh__class, javax_microedition_m3g_Camera__class, javax_microedition_m3g_Light__class;
extern RtClass javax_microedition_m3g_Appearance__class, javax_microedition_m3g_Texture2D__class;
extern RtClass javax_microedition_m3g_Image2D__class, javax_microedition_m3g_Material__class;
extern RtClass javax_microedition_m3g_Background__class, javax_microedition_m3g_Transform__class;
extern RtClass javax_microedition_m3g_CompositingMode__class;
extern RtClass javax_microedition_m3g_Graphics3D__class, javax_microedition_m3g_Loader__class;

/* Method tables (m3gb_scene.c) used by the classes of m3gb_object.c; the counts are checked where the tables are. */
extern const RtMethod m3gb_object3d_methods[], m3gb_mesh_methods[], m3gb_appearance_methods[], m3gb_texture_methods[];
extern const RtMethod m3gb_camera_methods[], m3gb_background_methods[];
extern const RtMethod m3gb_compositing_methods[];
enum { M3GB_N_COMPOSITING = 6 };
/* Appearance.getCompositingMode and setCompositingMode (m3gb_compositing.c), entries of m3gb_appearance_methods. */
jref m3gb_app_get_compositing(jref self);
void m3gb_app_set_compositing(jref self, jref cm);
enum { M3GB_N_OBJECT3D = 2, M3GB_N_MESH = 2, M3GB_N_APPEARANCE = 4, M3GB_N_TEXTURE = 2, M3GB_N_CAMERA = 2, M3GB_N_BACKGROUND = 2 };

/* Holder of a loaded file: takes ownership of `file`. Returns the holder or NULL (exception pending). */
jref m3gb_file_holder(M3GFile *file);
/* The Java object of a native object of the file of `holder` (the same object every time); NULL for NULL. */
jref m3gb_wrap(jref holder, M3GObject *obj);
/* The Java object of a native object reachable from `from` (same file), or NULL. */
jref m3gb_wrap_from(jref from, M3GObject *obj);
/* Native object of a Java Object3D whose type is `type`, or NULL (and NullPointerException for a null reference). */
M3GObject *m3gb_native(jref o, int type);

/* Calls fn on every Image2D of every loaded file still alive (texture caches tied to an SDL renderer). */
void m3gb_each_image(void (*fn)(M3GImage2D *im));

#endif
