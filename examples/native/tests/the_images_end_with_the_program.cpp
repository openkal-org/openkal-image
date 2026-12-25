// The end of a program and of the images it opened (docs/native.md): the images end among what
// the program does as it ends, after its objects that may use them; what was registered with their
// run-time runs, and what was written through it is written out. An image that calls its exit ends
// the program the same way.
#include <thread>
#include "program.h"
import mcpplibs.mtest;
using namespace mcpplibs::mtest;

namespace {
void say(const char* s) { std::puts(s); std::fflush(stdout); }
struct object {
    ~object() { say(sums_work(3) == 6 ? "the program's object goes, and uses the library" : "THE LIBRARY HAD ENDED"); }
};
void use_them() {
    sums_work(1);
    static object made_later;
    sums_write("what was written is kept until then\n");
}
constexpr const char* kEnd =
    "the program's object goes, and uses the library\n"
    "what was registered runs\n"
    "the library ends\n"
    "what was written is kept until then\n"
    "the run-time ends\n";
}  // namespace

child returns{"returns", [](std::vector<std::string>) { use_them(); return 5; }};
child exits{"exits", [](std::vector<std::string>) -> int { use_them(); std::exit(6); }};
child image_exits{"image-exits", [](std::vector<std::string>) -> int {
    std::atexit([] { say("the program's own function runs last"); });
    use_them();
    sums_exit(7);
    return 1;
}};
child on_a_thread{"image-exits-on-a-thread", [](std::vector<std::string>) -> int {
    use_them();
    std::thread([] { sums_exit(8); }).join();
    return 1;
}};

UTest of_its_own{"the_images_end_after_the_objects_that_use_them", [] {
    const ended r = run(child_command("returns")), e = run(child_command("exits"));
    expect(eq(r.said, std::string(kEnd))) << "main returns";
    expect(eq(r.status, 5));
    expect(eq(e.said, std::string(kEnd))) << "the program calls exit";
    expect(eq(e.status, 6));
}};

UTest of_an_image{"an_image_that_exits_ends_the_program_as_it_ends_itself", [] {
    const ended i = run(child_command("image-exits")), t = run(child_command("image-exits-on-a-thread"));
    expect(eq(i.said, kEnd + std::string("the program's own function runs last\n"))) << "with the program's functions run";
    expect(eq(i.status, 7));
    expect(eq(t.said, std::string(kEnd))) << "from a thread that is not the first";
    expect(eq(t.status, 8));
}};
