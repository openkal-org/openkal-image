#pragma once
// THE NAMES openkal 0.27 REPLACED THAT TAKE OR BUILD AN ARGUMENT (clause 12.5),
// each onto its successor, for an image built before. The others --- releases,
// property enquiries, stream views --- are generated (superseded.inc). An
// adapter is bound only where an image imports its name, so no other call takes
// this path.
//
// The handle types of 0.26 are those of 0.27 under other names, one word each:
// struct kal_net_conn and struct kal_channel are struct kal_conn, their
// listeners struct kal_listener, and struct kal_carried is struct kal_handle.
#include <openkal.h>
#include "runner.h"

namespace okrun::superseded {

#include "superseded.inc"

#if OKRUN_HAS_PROCESS
int kal_process_channel(::kal_stream* mine, ::kal_stream* theirs);
#endif

#if OKRUN_HAS_CONN
int kal_net_connect(const ::kal_endpoint* to, ::kal_conn* out);
int kal_net_connect_at(::kal_dir base, const char* name, kal_uintptr len, ::kal_conn* out);
int kal_net_listen(const ::kal_endpoint* local, ::kal_listener* out);
int kal_net_listen_at(::kal_dir base, const char* name, kal_uintptr len, ::kal_listener* out);
int kal_net_accept(::kal_listener l, ::kal_conn* out);
int kal_net_shutdown(::kal_conn c, int direction);
int kal_net_peer(::kal_conn c, ::kal_endpoint* out);
int kal_net_local(::kal_conn c, ::kal_endpoint* out);
int kal_net_listener_local(::kal_listener l, ::kal_endpoint* out);
int kal_channel_pair(::kal_conn* a, ::kal_conn* b);
int kal_channel_listen_at(::kal_dir base, const char* name, kal_uintptr len, ::kal_listener* out);
int kal_channel_connect_at(::kal_dir base, const char* name, kal_uintptr len, ::kal_conn* out);
int kal_channel_accept(::kal_listener l, ::kal_conn* out);
int kal_channel_adopt(::kal_stream s, ::kal_conn* out);
int kal_channel_send(::kal_conn ch, const void* bytes, kal_uintptr len, const ::kal_handle* handles,
                     kal_uintptr count);
int kal_channel_receive(::kal_conn ch, void* bytes, kal_uintptr room, kal_uintptr* len, ::kal_handle* handles,
                        kal_uintptr slots, kal_uintptr* count);
int kal_channel_limits(kal_uintptr* bytes, kal_uintptr* handles);
#endif

}  // namespace okrun::superseded
