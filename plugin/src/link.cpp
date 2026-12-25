// The message form between two programs (openidl, clause 6, "on an openkal link"), for a plugin that runs in a
// program of its own: the host's side and the plugin's are the same. A chain of calls has a connection of its own,
// made by the side whose thread begins it and sent to the other over the connection between the two programs, and a
// call made back in its course goes on it. A buffer is memory of a file with no name, which both programs map.
module;
#include <openkal/conn.h>
#include <openkal/fs.h>
#include <openkal/map.h>
#include "optional.h"

module openkal.plugin;

import std;

#include "wire.h"

namespace openkal::plugin::detail {
namespace {

namespace wire = openkal_plugin_wire;

// ---------------------------------------------------------------- memory both programs map

struct Mapping {
    kal_file file{};
    std::size_t size = 0;
};

std::mutex g_mappings_mutex;
// Never destroyed: a buffer may be let go as the program ends.
std::map<const std::byte*, Mapping>& mappings() {
    static auto* const all = new std::map<const std::byte*, Mapping>;
    return *all;
}

// The first `size' bytes of `file', which the answer owns; nothing where they cannot be mapped.
std::shared_ptr<std::byte> mapped(kal_file file, std::size_t size) {
    void* region = nullptr;
    if (kal_map_file(file, 0, size, KAL_MAP_WRITE | KAL_MAP_SHARED, &region) != kal_ok) return {};
    auto* const bytes = static_cast<std::byte*>(region);
    {
        const std::lock_guard lock(g_mappings_mutex);
        mappings()[bytes] = { file, size };
    }
    return std::shared_ptr<std::byte>(bytes, [file, size](std::byte* at) {
        {
            const std::lock_guard lock(g_mappings_mutex);
            mappings().erase(at);
        }
        kal_map_release(at, size);
        kal_close(kal_handle{ KAL_KIND_FILE, file.h });
    });
}

// The source of this program's buffers. Where the system has no such memory they are its own, and one of those does
// not cross to another program.
std::shared_ptr<std::byte> mappable(std::size_t size) {
    kal_file file{};
    const kal_dir none{};
    if (OPENKAL_PLUGIN_BOUND(kal_map_file) && OPENKAL_PLUGIN_BOUND(kal_fs_open)
        && kal_fs_open(none, "", 0, KAL_OPEN_READ | KAL_OPEN_WRITE | KAL_OPEN_ANONYMOUS, &file) == kal_ok) {
        if (kal_fs_truncate(file, size) == kal_ok)
            if (std::shared_ptr<std::byte> memory = mapped(file, size)) return memory;
        kal_close(kal_handle{ KAL_KIND_FILE, file.h });
    }
    return std::shared_ptr<std::byte>(new std::byte[size](), std::default_delete<std::byte[]>());
}

// Before any buffer of the program's: its own static objects may make some.
struct BuffersAreMappable {
    BuffersAreMappable() { openidl::set_buffer_source(&mappable); }
};
[[gnu::init_priority(200)]] const BuffersAreMappable buffers_are_mappable;

// ---------------------------------------------------------------- what came beside a message

// The handles that came with the message a thread is reading, in the order of the buffers in it.
struct Arrived {
    std::vector<kal_handle> handles;
    std::size_t next = 0;
    void take(std::vector<kal_handle>&& given) {
        wire::close_all(handles);
        handles = std::move(given);
        next = 0;
    }
    ~Arrived() { wire::close_all(handles); }
};
thread_local Arrived arrived;

std::vector<kal_handle> handles_of(const openidl::Writer& message) {
    std::vector<kal_handle> handles;
    for (const std::uint64_t word : message.beside())
        handles.push_back(kal_handle{ KAL_KIND_FILE, static_cast<kal_uintptr>(word) });
    return handles;
}

int ended_with(std::string& answer, const std::string& why) {
    openidl::Writer out;
    out.put(why);
    answer = out.take();
    return openidl_ended;
}

// The link whose connection this thread serves, if it serves one; cleared where the link is destroyed under it.
thread_local const Link* served = nullptr;

}  // namespace

Link::~Link() {
    if (served == this) served = nullptr;
}

void Link::put_buffer(openidl::Writer& out, const openidl::Buffer& buffer) {
    out.number<std::uint32_t>(0);
    out.number<std::uint64_t>(buffer.size());
    out.number<std::uint64_t>(0);
    if (buffer.size() == 0) return;
    const std::lock_guard lock(g_mappings_mutex);
    const auto found = mappings().find(buffer.data());
    if (found == mappings().end() || buffer.size() > found->second.size)
        throw openidl::Malformed("openidl: a buffer that crosses to another program is one openidl::Buffer made, or "
                                 "one that came from the other");
    out.beside(found->second.file.h, buffer.memory());
}

openidl::Buffer Link::get_buffer(openidl::Reader& in) {
    const auto keeper = in.number<std::uint32_t>();
    const auto size = in.number<std::uint64_t>();
    const auto address = in.number<std::uint64_t>();
    if (size == 0) return {};
    if (keeper != 0 || address != 0 || size > std::numeric_limits<std::size_t>::max()
        || arrived.next >= arrived.handles.size() || arrived.handles[arrived.next].kind != KAL_KIND_FILE)
        throw openidl::Malformed("openidl: a buffer that is nowhere");
    const kal_file file{ arrived.handles[arrived.next].h };
    arrived.handles[arrived.next++].h = 0;
    // The other program states the size. A mapping longer than its file is refused by the call (openkal, map.h), and the
    // file is asked nothing else: where such memory is reached by mapping only, it has no position (clause 7.23).
    std::shared_ptr<std::byte> memory = mapped(file, static_cast<std::size_t>(size));
    if (!memory) {
        kal_close(kal_handle{ KAL_KIND_FILE, file.h });
        throw openidl::Malformed("openidl: a buffer that is not of its size");
    }
    return openidl::Buffer(std::move(memory), static_cast<std::size_t>(size));
}

std::string Link::why_gone() {
    const std::lock_guard lock(gone_mutex_);
    if (gone_.empty()) gone_ = lost();
    return gone_;
}

bool Link::own_connection(std::uint64_t& out) {
    const auto thread = std::this_thread::get_id();
    {
        const std::lock_guard lock(mutex_);
        if (const auto found = links_.find(thread); found != links_.end()) {
            out = found->second.first;
            return true;
        }
    }
    // One at a time is on its way: what the connection between the two programs holds is then a few short messages, and
    // no thread waits for room in it.
    const std::lock_guard alone(making_);
    kal_conn near{}, far{};
    if (kal_conn_pair(wire::shape, &near, &far) != kal_ok) return false;
    const kal_handle carried{ KAL_KIND_CONN, far.h };
    std::unique_lock lock(mutex_);
    taken_ = false;
    if (!over_ && wire::send(kal_conn{ static_cast<kal_uintptr>(control_) }, wire::linked, 0, 0, {}, { &carried, 1 }))
        told_.wait(lock, [this] { return taken_ || over_; });
    wire::close(far);
    if (!taken_) {
        wire::close(near);
        return false;
    }
    links_.emplace(thread, std::pair{ static_cast<std::uint64_t>(near.h), true });
    out = near.h;
    return true;
}

bool Link::answer_call(std::uint64_t connection, std::uint32_t object, std::uint32_t function, const std::string& bytes) {
    // A call may release the last object of this side's; it is not destroyed under it.
    const std::shared_ptr<openidl::Side> alive = weak_from_this().lock();
    openidl::Writer out{ this };
    const int kind = this->answer(object, function, bytes.data(), bytes.size(), out);
    return wire::send(kal_conn{ static_cast<kal_uintptr>(connection) }, static_cast<std::uint32_t>(kind + 1), 0, 0,
                      out.bytes(), handles_of(out));
}

int Link::transfer(std::uint32_t object, std::uint32_t function, const openidl::Writer& arguments, std::string& answer) {
    {
        const std::lock_guard lock(gone_mutex_);
        if (!gone_.empty()) return ended_with(answer, gone_);
    }
    struct Outermost {
        Link& link;
        const bool is;
        explicit Outermost(Link& of) : link(of), is(of.entered()) {}
        ~Outermost() {
            if (is) link.left();
        }
    } const outermost(*this);

    std::uint64_t connection = 0;
    if (!own_connection(connection)
        || !wire::send(kal_conn{ static_cast<kal_uintptr>(connection) }, wire::call, object, function, arguments.bytes(),
                       handles_of(arguments)))
        return ended_with(answer, why_gone());
    for (;;) {
        std::optional<wire::Message> message = wire::receive(kal_conn{ static_cast<kal_uintptr>(connection) });
        if (!message || message->kind > wire::ended) return ended_with(answer, why_gone());
        arrived.take(std::move(message->handles));
        if (message->kind != wire::call) {
            answer = std::move(message->bytes);
            return static_cast<int>(message->kind - 1);
        }
        if (!answer_call(connection, message->object, message->function, message->bytes))
            return ended_with(answer, why_gone());
    }
}

void Link::serve(std::uint64_t connection) noexcept {
    const auto thread = std::this_thread::get_id();
    served = this;
    try {
        {
            const std::lock_guard lock(mutex_);
            links_[thread] = { connection, false };   // a call made in the course of one on it goes on it
        }
        for (;;) {
            std::optional<wire::Message> message = wire::receive(kal_conn{ static_cast<kal_uintptr>(connection) });
            if (!message || message->kind != wire::call) break;
            arrived.take(std::move(message->handles));
            const bool sent = answer_call(connection, message->object, message->function, message->bytes);
            if (served != this) {   // this link ended with the call; nothing of it is left to touch
                wire::close(kal_conn{ static_cast<kal_uintptr>(connection) });
                return;
            }
            if (!sent) break;
        }
    } catch (...) {
    }
    wire::close(kal_conn{ static_cast<kal_uintptr>(connection) });
    served = nullptr;
    const std::lock_guard lock(mutex_);
    links_.erase(thread);
    --busy_;
    idle_.notify_all();
}

void Link::run() noexcept {
    const kal_conn control{ static_cast<kal_uintptr>(control_) };
    for (;;) {
        std::optional<wire::Message> message = wire::receive(control);
        const std::lock_guard lock(mutex_);
        if (message && message->kind == wire::taken) {
            taken_ = true;
            told_.notify_all();
            continue;
        }
        if (!message || message->kind != wire::linked || message->handles.size() != 1
            || message->handles.front().kind != KAL_KIND_CONN) {
            if (message) wire::close_all(message->handles);
            over_ = true;
            told_.notify_all();
            return;
        }
        wire::send(control, wire::taken, 0, 0, {});
        const std::uint64_t connection = message->handles.front().h;
        ++busy_;
        try {
            serving_.emplace_back([this, connection] { serve(connection); });
        } catch (...) {
            --busy_;
            wire::close(kal_conn{ static_cast<kal_uintptr>(connection) });
        }
    }
}

void Link::hang_up() noexcept {
    const std::lock_guard lock(mutex_);
    std::erase_if(links_, [](const auto& entry) {
        if (!entry.second.second) return false;
        wire::close(kal_conn{ static_cast<kal_uintptr>(entry.second.first) });
        return true;
    });
}

bool Link::join(std::optional<std::chrono::milliseconds> limit) noexcept {
    std::vector<std::thread> threads;
    bool idle = true;
    {
        std::unique_lock lock(mutex_);
        const auto none = [this] { return busy_ == (served == this ? 1u : 0u); };
        if (limit) idle = idle_.wait_for(lock, *limit, none);
        else idle_.wait(lock, none);
        threads.swap(serving_);
    }
    for (std::thread& thread : threads)
        if (!idle || thread.get_id() == std::this_thread::get_id()) thread.detach();
        else thread.join();
    return idle;
}

}  // namespace openkal::plugin::detail
