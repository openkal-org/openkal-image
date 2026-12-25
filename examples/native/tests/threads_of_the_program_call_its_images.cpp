// The threads of a program and the images it calls (docs/native.md): none was started by the
// images' run-time, which has a record of each for as long as the thread runs.
//
//   1. sixteen threads open the library and call it at once, and it is opened once;
//   2. twenty thousand threads that end leave no record and no memory;
//   3. a thousand threads are there at once;
//   4. an object of a thread's own may use the images as it is destroyed;
//   5. the program's function, called on a task the image started, may call the image;
//   6. an image the program closed stays until a task it started has returned from it.
#include <oki.h>
#include <atomic>
#include <chrono>
#include <latch>
#include <thread>
#include "program.h"
#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif
import mcpplibs.mtest;
using namespace mcpplibs::mtest;

namespace {

// The most memory this program has had resident, in bytes.
unsigned long long resident() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS m{};
    K32GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof m);
    return m.PeakWorkingSetSize;
#else
    rusage u{};
    ::getrusage(RUSAGE_SELF, &u);
#if defined(__APPLE__)
    return static_cast<unsigned long long>(u.ru_maxrss);
#else
    return static_cast<unsigned long long>(u.ru_maxrss) * 1024;
#endif
#endif
}

// `count' threads, `at_once' of them at a time, each calling the image.
int threads(int count, int at_once) {
    std::atomic<int> right = 0;
    for (int made = 0; made < count; made += at_once) {
        std::vector<std::thread> some;
        for (int i = 0; i < at_once; ++i) some.emplace_back([&right, i] { right += sums_work(100 + i) == (100ll + i) * (101 + i) / 2; });
        for (auto& t : some) t.join();
    }
    return right;
}

struct of_a_thread {
    int calls = 0;
    ~of_a_thread() { if (calls != 0) sums_work(1); }
};
thread_local of_a_thread t_object;

std::atomic<long long> g_answered = 0;
void IMAGE_ABI of_the_program() { g_answered = sums_work(10); }

// The image of a program that has opened nothing else: closed at once, while a task of it runs.
int closes(std::vector<std::string>) {
    char why[512];
    oki_image *library = nullptr, *again = nullptr;
    if (oki_open("libsums.okso", 0, &library, why, sizeof why) != 0) return 1;
    static long long done = 0;
    if (reinterpret_cast<int (IMAGE_ABI*)(long long*)>(oki_symbol(library, "sums_linger"))(&done) != 0) return 2;
    oki_close(library);
    if (oki_open("libsums.okso", OKI_HELD, &again, why, sizeof why) != 0) return 3;       // the task holds it
    oki_close(again);
    while (__atomic_load_n(&done, __ATOMIC_ACQUIRE) == 0) std::this_thread::yield();
    if (done != 5050) return 4;
    for (int i = 0; i < 5000; ++i) {                                                        // and then nobody
        if (oki_open("libsums.okso", OKI_HELD, &again, why, sizeof why) != 0) return 0;
        oki_close(again);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return 5;
}

}  // namespace

child closing{"closes", closes};

UTest at_once{"sixteen_threads_open_and_call_at_once", [] {
    std::latch ready(16);
    std::atomic<int> right = 0;
    std::vector<std::thread> all;
    for (int i = 0; i < 16; ++i)
        all.emplace_back([&] {
            ready.arrive_and_wait();
            char why[512];
            okrun_library* const mine = okrun_open_library("libsums.okso", nullptr, why, sizeof why);
            bool holds = mine != nullptr && mine == sums();
            for (int n = 0; n < 1000; ++n) holds = holds && sums_work(n) == n * (n + 1ll) / 2;
            okrun_close(mine);
            right += holds;
        });
    for (auto& t : all) t.join();
    expect(eq(right.load(), 16)) << "each had the one library, and every answer";
}};

UTest many{"twenty_thousand_threads_leave_nothing", [] {
    threads(1000, 50);
    const int here = sums_records(), ended = sums_ended();
    const unsigned long long before = resident();
    expect(eq(threads(20000, 50), 20000)) << "every answer";
    expect(eq(sums_records(), here)) << "a record of each stayed only while it ran";
    expect(eq(sums_ended() - ended, 20000)) << "each was told of once";
    const unsigned long long grew = resident() - before;
    expect(grew < (16ull << 20)) << "resident memory grew by" << grew << "bytes";
}};

UTest together{"a_thousand_threads_are_there_at_once", [] {
    const int here = sums_records();
    std::latch called(1000), leave(1);
    std::atomic<int> right = 0;
    std::vector<std::thread> all;
    for (int i = 0; i < 1000; ++i)
        all.emplace_back([&] { right += sums_work(3) == 6; called.count_down(); leave.wait(); });
    called.wait();
    expect(eq(sums_records(), here + 1000)) << "a record of each";
    leave.count_down();
    for (auto& t : all) t.join();
    expect(eq(right.load(), 1000)) << "every answer";
    expect(eq(sums_records(), here)) << "and none is left";
}};

UTest objects{"an_object_of_a_threads_own_uses_the_images_as_it_goes", [] {
    const int here = sums_records(), ended = sums_ended();
    std::thread([] { ++t_object.calls; }).join();                       // the image is called as the thread ends only
    std::thread([] { sums_work(1); ++t_object.calls; }).join();
    expect(eq(sums_records(), here)) << "no record is left";
    expect(eq(sums_ended() - ended, 2)) << "each thread was told of once, after its objects had gone";
}};

UTest lingers{"an_image_stays_while_a_task_of_it_runs", [] {
    const ended e = run(child_command("closes"));
    expect(eq(e.status, 0)) << e.said;
    expect(eq(e.said, std::string("the library ends\nthe run-time ends\n"))) << "and it ended when the task had returned";
}};

UTest back{"the_programs_function_on_a_task_of_the_image_calls_it", [] {
    const int here = sums_records();
    expect(image_call<int>("sums_on_a_task", &of_the_program) == 0) << "the task ran and was joined";
    expect(eq(g_answered.load(), 55ll)) << "the call from it was answered";
    expect(eq(sums_records(), here)) << "no record of the task is left";
}};
