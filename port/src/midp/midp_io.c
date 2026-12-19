/*
 * midp_io.c - javax.microedition.io (Generic Connection Framework) and javax.wireless.messaging (WMA) on a PC
 * without phone network: Connector.open throws ConnectionNotFoundException for every name, as a device that does
 * not support the protocol must. The connection and message interfaces exist only for casts and catch clauses:
 * no object ever implements them.
 * Source: CLDC 1.0 Connector.open ("ConnectionNotFoundException - if the target of the name cannot be found, or if
 * the requested protocol type is not supported"), MIDP 2.0 HttpConnection, WMA 1.1 MessageConnection, TextMessage.
 * Reliability: certain.
 */
#include "midp.h"

#define IFACE(M_, NAME, IFS, N) RtClass M_##__class = {.name = NAME, .interfaces = IFS, .ninterfaces = N,          \
	.flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT, .size = sizeof(struct java_lang_Object),        \
	.init_state = RT_INIT_DONE}

RT_THROWABLE_LAYOUT(javax_microedition_io_ConnectionNotFoundException)
RT_EXCEPTION_CLASS(javax_microedition_io_ConnectionNotFoundException, "javax/microedition/io/ConnectionNotFoundException",
	java_io_IOException)

IFACE(javax_microedition_io_Connection, "javax/microedition/io/Connection", NULL, 0);
static RtClass *const connection_ifaces[] = {&javax_microedition_io_Connection__class};
IFACE(javax_microedition_io_InputConnection, "javax/microedition/io/InputConnection", connection_ifaces, 1);
IFACE(javax_microedition_io_OutputConnection, "javax/microedition/io/OutputConnection", connection_ifaces, 1);
static RtClass *const stream_ifaces[] = {&javax_microedition_io_InputConnection__class, &javax_microedition_io_OutputConnection__class};
IFACE(javax_microedition_io_StreamConnection, "javax/microedition/io/StreamConnection", stream_ifaces, 2);
static RtClass *const content_ifaces[] = {&javax_microedition_io_StreamConnection__class};
IFACE(javax_microedition_io_ContentConnection, "javax/microedition/io/ContentConnection", content_ifaces, 1);
static RtClass *const http_ifaces[] = {&javax_microedition_io_ContentConnection__class};
IFACE(javax_microedition_io_HttpConnection, "javax/microedition/io/HttpConnection", http_ifaces, 1);

IFACE(javax_wireless_messaging_MessageConnection, "javax/wireless/messaging/MessageConnection", connection_ifaces, 1);
IFACE(javax_wireless_messaging_Message, "javax/wireless/messaging/Message", NULL, 0);
static RtClass *const message_ifaces[] = {&javax_wireless_messaging_Message__class};
IFACE(javax_wireless_messaging_TextMessage, "javax/wireless/messaging/TextMessage", message_ifaces, 1);
IFACE(javax_wireless_messaging_BinaryMessage, "javax/wireless/messaging/BinaryMessage", message_ifaces, 1);

RtClass javax_microedition_io_Connector__class = {.name = "javax/microedition/io/Connector", .super = &java_lang_Object__class,
	.flags = RT_ACC_PUBLIC, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};

jref javax_microedition_io_Connector_open__Ljava_lang_String_2(jref name)
{
	if (rt_nchk(name))
		return NULL;
	rt_throw_new(&javax_microedition_io_ConnectionNotFoundException__class, "no network connections on this platform");
	return NULL;
}

jref javax_microedition_io_Connector_open__Ljava_lang_String_2I(jref name, jint mode)
{
	(void)mode;
	return javax_microedition_io_Connector_open__Ljava_lang_String_2(name);
}

jref javax_microedition_io_Connector_open__Ljava_lang_String_2IZ(jref name, jint mode, jint timeouts)
{
	(void)mode, (void)timeouts;
	return javax_microedition_io_Connector_open__Ljava_lang_String_2(name);
}
