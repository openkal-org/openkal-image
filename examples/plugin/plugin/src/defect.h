// What a defective plugin does (acme.defect). Included after `import std;', `import acme.defect;' and the openkal
// headers. A plugin is the machine's own code: on Linux it asks the system itself, past openkal, as a hostile one
// would, so that what refuses a confined one is the system.

struct Broken final : acme::Defect {
    void crash() override {
        volatile int* volatile nowhere = nullptr;
        *nowhere = 1;
    }
    void allocate() override {
        std::vector<std::unique_ptr<char[]>> kept;
        for (;;) {
            std::unique_ptr<char[]> more(new (std::nothrow) char[1u << 20]);
            if (!more) continue;   // a system that refuses the memory ends the program as it reaches its limit
            for (std::size_t i = 0; i < (1u << 20); i += 4096) more[i] = 1;
            kept.push_back(std::move(more));
        }
    }
    void spin() override {
        for (volatile std::uint64_t turns = 0;;) turns = turns + 1;
    }
    void leave(std::int32_t status) override { std::exit(status); }

    std::string read(const std::string& file) override {
        if (on_linux()) {
            const long fd = system(numbers.openat, -100, reinterpret_cast<long>(file.c_str()), 0 /* O_RDONLY */);
            if (fd < 0) return "refused";
            system(numbers.close, fd);
            return "read";
        }
        return std::ifstream(file) ? "read" : "refused";
    }
    std::string write(const std::string& file) override {
        if (on_linux()) {
            const long fd = system(numbers.openat, -100, reinterpret_cast<long>(file.c_str()),
                                   0x241 /* O_WRONLY | O_CREAT | O_TRUNC */, 0644);
            if (fd < 0) return "refused";
            system(numbers.close, fd);
            return "written";
        }
        return std::ofstream(file) ? "written" : "refused";
    }
    std::string network() override {
        if (on_linux()) {
            const long fd = system(numbers.socket, 2 /* AF_INET */, 1 /* SOCK_STREAM */, 0);
            if (fd < 0) return "refused";
            system(numbers.close, fd);
            return "reached";
        }
        kal_endpoint loopback{};
        loopback.addr[0] = 127;
        loopback.addr[3] = 1;
        loopback.addr_len = 4;
        kal_place at{};
        at.size = sizeof at;
        at.endpoint = &loopback;
        kal_listener listener{};
        if (kal_conn_listen(0, &at, &listener) != kal_ok) return "refused";
        kal_close(kal_handle{ KAL_KIND_LISTENER, listener.h });
        return "reached";
    }
    std::uint64_t private_memory() const override {
        if (!on_linux()) return 0;
        const long fd = system(numbers.openat, -100, reinterpret_cast<long>("/proc/self/status"), 0);
        if (fd < 0) return 0;
        char text[4096] = {};
        const long n = system(numbers.read, fd, reinterpret_cast<long>(text), sizeof text - 1);
        system(numbers.close, fd);
        const std::string_view status(text, n > 0 ? static_cast<std::size_t>(n) : 0);
        const std::size_t at = status.find("RssAnon:");
        if (at == std::string_view::npos) return 0;
        std::uint64_t kib = 0;
        const std::size_t digit = status.find_first_of("0123456789", at);
        std::from_chars(status.data() + digit, status.data() + status.size(), kib);
        return kib * 1024;
    }

private:
    static bool on_linux() {
        char system_name[16];
        const kal_intptr n = kal_env_system(system_name, sizeof system_name);
        return n == 5 && std::string_view(system_name, 5) == "linux";
    }
#if defined(__x86_64__)
    static constexpr struct { long openat, read, close, socket; } numbers{ 257, 0, 3, 41 };
    static long system(long number, long a = 0, long b = 0, long c = 0, long d = 0) {
        long result = 0;
        register long fourth __asm__("r10") = d;
        __asm__ volatile("syscall" : "=a"(result) : "a"(number), "D"(a), "S"(b), "d"(c), "r"(fourth) : "rcx", "r11", "memory");
        return result;
    }
#else
    static constexpr struct { long openat, read, close, socket; } numbers{ 56, 63, 57, 198 };
    static long system(long number, long a = 0, long b = 0, long c = 0, long d = 0) {
        register long n __asm__("x8") = number;
        register long x0 __asm__("x0") = a;
        register long x1 __asm__("x1") = b;
        register long x2 __asm__("x2") = c;
        register long x3 __asm__("x3") = d;
        __asm__ volatile("svc 0" : "+r"(x0) : "r"(n), "r"(x1), "r"(x2), "r"(x3) : "memory");
        return x0;
    }
#endif
};

// The byte of memory both sides see, written and read by two threads.
inline std::atomic_ref<std::byte> told_byte(const openidl::Buffer& told, std::size_t at) {
    return std::atomic_ref<std::byte>(told.bytes()[at]);
}

struct Stays final : acme::Lasting {
    void thread(openidl::Buffer told) override {
        std::thread([told] {
            while (told_byte(told, 0).load() == std::byte{ 0 }) std::this_thread::sleep_for(std::chrono::milliseconds(20));
            told_byte(told, 1).store(std::byte{ 1 });
        }).detach();
    }
    void local(openidl::Buffer told) override {
        struct Last {
            openidl::Buffer told;
            ~Last() { if (told.size() > 1) told_byte(told, 1).store(std::byte{ 1 }); }
        };
        thread_local Last last;
        last.told = std::move(told);
    }
};
