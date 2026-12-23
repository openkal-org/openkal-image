// The replaced names that take or build an argument (superseded.h).
#include "superseded.h"

namespace okrun::superseded {

#if OKRUN_HAS_PROCESS
int kal_process_channel(::kal_stream* mine, ::kal_stream* theirs) { return ::kal_process_pipe(mine, theirs); }
#endif

#if OKRUN_HAS_CONN
namespace {

// The shape of 0.26's channel: messages, with handles.
constexpr kal_uintptr kChannel = KAL_CONN_MESSAGE | KAL_CONN_HANDLES;

::kal_place named(::kal_dir base, const char* name, kal_uintptr len) {
    return { sizeof(::kal_place), base, name, len, nullptr };
}
::kal_place addressed(const ::kal_endpoint* endpoint) {
    return { sizeof(::kal_place), { 0 }, nullptr, 0, endpoint };
}
int open(kal_uintptr shape, const ::kal_place& at, ::kal_conn* out) { return ::kal_conn_open(shape, &at, out); }
int listen(kal_uintptr shape, const ::kal_place& at, ::kal_listener* out) { return ::kal_conn_listen(shape, &at, out); }

}  // namespace

int kal_net_connect(const ::kal_endpoint* to, ::kal_conn* out) { return open(0, addressed(to), out); }
int kal_net_connect_at(::kal_dir base, const char* name, kal_uintptr len, ::kal_conn* out) {
    return open(0, named(base, name, len), out);
}
int kal_net_listen(const ::kal_endpoint* local, ::kal_listener* out) { return listen(0, addressed(local), out); }
int kal_net_listen_at(::kal_dir base, const char* name, kal_uintptr len, ::kal_listener* out) {
    return listen(0, named(base, name, len), out);
}
int kal_net_accept(::kal_listener l, ::kal_conn* out) { return ::kal_conn_accept(l, out); }
int kal_net_shutdown(::kal_conn c, int direction) { return ::kal_conn_shutdown(c, direction); }
int kal_net_peer(::kal_conn c, ::kal_endpoint* out) {
    return ::kal_conn_endpoint({ KAL_KIND_CONN, c.h }, KAL_CONN_PEER, out);
}
int kal_net_local(::kal_conn c, ::kal_endpoint* out) {
    return ::kal_conn_endpoint({ KAL_KIND_CONN, c.h }, KAL_CONN_LOCAL, out);
}
int kal_net_listener_local(::kal_listener l, ::kal_endpoint* out) {
    return ::kal_conn_endpoint({ KAL_KIND_LISTENER, l.h }, KAL_CONN_LOCAL, out);
}

int kal_channel_pair(::kal_conn* a, ::kal_conn* b) { return ::kal_conn_pair(kChannel, a, b); }
int kal_channel_listen_at(::kal_dir base, const char* name, kal_uintptr len, ::kal_listener* out) {
    return listen(kChannel, named(base, name, len), out);
}
int kal_channel_connect_at(::kal_dir base, const char* name, kal_uintptr len, ::kal_conn* out) {
    return open(kChannel, named(base, name, len), out);
}
int kal_channel_accept(::kal_listener l, ::kal_conn* out) { return ::kal_conn_accept(l, out); }
int kal_channel_adopt(::kal_stream s, ::kal_conn* out) { return ::kal_conn_adopt(s, kChannel, out); }
int kal_channel_limits(kal_uintptr* bytes, kal_uintptr* handles) {
    return ::kal_conn_limits(kChannel, bytes, handles);
}

int kal_channel_send(::kal_conn ch, const void* bytes, kal_uintptr len, const ::kal_handle* handles,
                     kal_uintptr count) {
    const ::kal_message m{ sizeof(::kal_message), const_cast<void*>(bytes), len,
                           const_cast<::kal_handle*>(handles), count };
    kal_uintptr sent = 0;
    return ::kal_conn_send(ch, &m, &sent);
}

// The room in and what arrived out were two words each. A stream received is
// KAL_KIND_STREAM_OWNED from 0.27 and was KAL_CARRY_STREAM (the word of
// KAL_KIND_STREAM) before, so it is told as the image knows it.
int kal_channel_receive(::kal_conn ch, void* bytes, kal_uintptr room, kal_uintptr* len, ::kal_handle* handles,
                        kal_uintptr slots, kal_uintptr* count) {
    if (!len || !count) return kal_err_invalid;
    ::kal_message m{ sizeof(::kal_message), bytes, room, handles, slots };
    const int rc = ::kal_conn_recv(ch, &m);
    if (rc != kal_ok && rc != kal_err_no_space) return rc;
    *len = m.len;
    *count = m.count;
    for (kal_uintptr i = 0; rc == kal_ok && i < m.count; ++i)
        if (handles[i].kind == KAL_KIND_STREAM_OWNED) handles[i].kind = KAL_KIND_STREAM;
    return rc;
}
#endif

}  // namespace okrun::superseded
