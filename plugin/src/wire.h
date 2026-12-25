// The messages a host of plugins and `okplug' exchange, over openkal's connections (openidl, clause 6): a header of
// four unsigned integers of 32 bits, then the bytes, with the handles beside them; what one message of the connection
// does not hold continues in the ones that follow. Included after `import std' and the openkal headers.
#ifndef OPENKAL_PLUGIN_WIRE_H
#define OPENKAL_PLUGIN_WIRE_H

namespace openkal_plugin_wire {

enum : std::uint32_t {
    // openidl's (clause 6): a call, and its three answers.
    call = 0, result = 1, failure = 2, ended = 3,
    // Between a host and the program a plugin runs in.
    boot = 16,        // host: the file, and the control connection beside it
    stated = 17,      // program: what the plugin states
    refused = 18,     // program: it could not be opened; object 1: it is another form, else a failure
    start = 19,       // host: which statement, and the lines in common
    linked = 20,      // either: a connection for a chain of calls, beside it
    quit = 21,        // host: the program ends
    taken = 22,       // either: the connection that came beside a message on this one is here
};

// WHO SENDS A CONNECTION HOLDS IT UNTIL IT IS `taken'. Whenever a program closes a local socket, the kernel of macOS
// looks for sockets that only messages still refer to, takes one that is on its way for such a socket, and ends it: the
// receiver has a connection that is over (macOS 15: 8 of 100 plugins opened one after the other). No system tells a
// sender that its message was read, so the receiver does.

inline constexpr kal_uintptr shape = KAL_CONN_MESSAGE | KAL_CONN_HANDLES;

struct Message {
    std::uint32_t kind = 0, object = 0, function = 0;
    std::string bytes;
    std::vector<kal_handle> handles;
};

// What one message of a connection carries here, the same at both ends of a connection within one system.
struct Room {
    std::size_t bytes = 4096, handles = 16;
    inline Room() {   // in a module a member defined here is not inline of itself
        kal_uintptr most = 0, carried = 0;
        if (kal_conn_limits(shape, &most, &carried) != kal_ok) return;
        bytes = std::min<kal_uintptr>(most, 65536);
        handles = std::min<kal_uintptr>(carried, 16);
    }
};

inline void close_all(std::vector<kal_handle>& handles) {
    for (const kal_handle& handle : handles)
        if (handle.h != 0) kal_close(handle);
    handles.clear();
}

/// False where the other end is no more.
inline bool send(kal_conn to, std::uint32_t kind, std::uint32_t object, std::uint32_t function, std::string_view bytes,
                 std::span<const kal_handle> handles = {}) {
    static const Room room;
    std::string all;
    all.reserve(16 + bytes.size());
    for (const std::uint32_t number : { kind, object, function, static_cast<std::uint32_t>(bytes.size()) })
        for (int i = 0; i < 4; ++i) all.push_back(static_cast<char>(number >> (8 * i)));
    all.append(bytes);

    const std::size_t parts = std::max({ (all.size() + room.bytes - 1) / room.bytes,
                                         (handles.size() + room.handles - 1) / room.handles, std::size_t{ 1 } });
    std::size_t sent_bytes = 0, sent_handles = 0;
    for (std::size_t part = 0; part < parts; ++part) {
        const std::size_t length = (all.size() - sent_bytes + (parts - part) - 1) / (parts - part);
        const std::size_t count = std::min(room.handles, handles.size() - sent_handles);
        kal_message message{ sizeof message, all.data() + sent_bytes, length,
                             const_cast<kal_handle*>(handles.data()) + sent_handles, count };
        kal_uintptr taken = 0;
        if (kal_conn_send(to, &message, &taken) != kal_ok || taken != length) return false;
        sent_bytes += length;
        sent_handles += count;
    }
    return true;
}

/// Nothing where the other end is no more, or sent what is no message.
inline std::optional<Message> receive(kal_conn from) {
    static const Room room;
    Message message;
    std::string part(room.bytes, '\0');
    std::vector<kal_handle> slots(room.handles);
    std::size_t size = 0;
    bool first = true;
    do {
        kal_message one{ sizeof one, part.data(), part.size(), slots.data(), slots.size() };
        if (kal_conn_recv(from, &one) != kal_ok || one.len == 0 || (first && one.len < 16)) {
            close_all(message.handles);
            return std::nullopt;
        }
        message.handles.insert(message.handles.end(), slots.begin(), slots.begin() + static_cast<std::ptrdiff_t>(one.count));
        std::string_view bytes(part.data(), one.len);
        if (first) {
            std::uint32_t number[4] = {};
            for (int n = 0; n < 4; ++n)
                for (int i = 0; i < 4; ++i)
                    number[n] |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[4 * n + i])) << (8 * i);
            message.kind = number[0];
            message.object = number[1];
            message.function = number[2];
            size = number[3];
            bytes.remove_prefix(16);
            first = false;
        }
        if (bytes.size() > size - message.bytes.size() || size > 0x7fffffff) {
            close_all(message.handles);
            return std::nullopt;
        }
        message.bytes.append(bytes);
    } while (message.bytes.size() < size);
    return message;
}

inline void close(kal_conn connection) { kal_close(kal_handle{ KAL_KIND_CONN, connection.h }); }

}  // namespace openkal_plugin_wire

#endif
