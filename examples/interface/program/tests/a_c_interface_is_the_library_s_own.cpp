// Each rule of the C interface (openkal-image docs/interface.md) by a declaration of rows.h.
#include <rows.h>
#include <cerrno>
#include <cstring>
#include <string>
#include <vector>
import mcpplibs.mtest;

using namespace mcpplibs::mtest;

static okb_long visited(signed char kind, okb_long value, void* context) {
    *static_cast<long*>(context) += kind;
    return 10 * value;
}
static okb_long doubled(signed char, okb_long value, void*) { return 2 * value; }
static int sunk(void* context, int level) { *static_cast<int*>(context) = level; return level + 1; }
static void* allocated(void* context, size_t size) { ++*static_cast<int*>(context); return operator new(size); }
static void released(void* context, void* p) { *static_cast<int*>(context) += 10; operator delete(p); }

UTest widths{"a long and a wide character have the image's width", [] {
    expect(sizeof(rows_count) == 8u && sizeof(rows_total) == 24u);
    expect(rows_add(-1, 1ll << 40) == (1ll << 40) - 1);
    const okb_wchar text[] = { 'w', 'i', 'd', 'e', 0 };
    expect(rows_length(text) == 4u);
    const okb_long values[] = { 1ll << 33, 5, -3 };
    const auto total = rows_sum(values, 3);
    expect(total.sum == (1ll << 33) + 2 && total.count == 3u && total.mark == '=');
    okb_ulong value = 1ull << 35;
    rows_double(&value);
    expect(value == 1ull << 36);
    expect(rows_long_long(41) == 42);
}};

UTest narrow{"a result narrower than a register is taken whole", [] {
    expect(rows_even(4) && !rows_even(7));
    expect(rows_opposite(5) == -5 && rows_opposite(-128) == -128);
}};

UTest arguments{"what follows `...' is passed on", [] {
    char out[256];
    expect(rows_format(out, sizeof out, "%s %d %.3f %ld %lu %lld|%5s|%-4d|%*d%%", "text", -7, 2.5, -9l, 4000000000ul, 1ll << 40, "ab", 3, 4, 42) > 0);
    expect(std::string(out) == "text -7 2.500 -9 4000000000 1099511627776|   ab|3   |  42%") << out;
    // More of either kind than there are registers for, by a function that has no form with a list.
    rows_say(out, "%d %g %d %g %d %g %d %g %d %g %s %g %c %g %g %g %u", 1, 0.5, 2, 1.5, 3, 2.5, 4, 3.5, 5, 4.5, "six", 5.5, 'c', 6.5, 7.5, 8.5, 4294967295u);
    expect(std::string(out) == "1 0.5 2 1.5 3 2.5 4 3.5 5 4.5 six 5.5 c 6.5 7.5 8.5 4294967295") << out;
    // Words whose kinds nothing says: a number, an address, a function of the program.
    int level = 0;
    rows_set(ROWS_SET_LEVEL, 17);
    rows_set(ROWS_GET_LEVEL, &level);
    expect(level == 17);
    level = 0;
    expect(rows_set(ROWS_SET_SINK, &sunk, &level) == 18 && level == 17);
}};

UTest variables{"a constant is the program's, a variable the image's", [] {
    expect(std::string(rows_version) == "2.1 \"rows\"" && rows_limit == -12 && rows_ratio == 0.375 && std::string(rows_author) == "the image");
    rows_level = 5;
    int level = 0;
    rows_set(ROWS_GET_LEVEL, &level);
    expect(level == 5);
    rows_table[2] += 40;
    expect(rows_table[0] == 1 && rows_table[2] == 43);
}};

UTest functions{"a function of the program is called by the library", [] {
    const okb_long values[] = { 1, 2, 3 };
    long kinds = 0;
    expect(rows_each(values, 3, &visited, &kinds) == 60 && kinds == -6);
    expect(rows_each(values, 3, &doubled, nullptr) == 12);
    // A value with a meaning of its own is no function.
    expect(rows_each(values, 3, ROWS_NOTHING, nullptr) == 0 && rows_each(values, 3, ROWS_ADDS, nullptr) == 6);
    int done = 0;
    expect(rows_keep([](void* d) { ++*static_cast<int*>(d); }, &done) == 1);
    rows_let_go();
    expect(done == 1);
}};

UTest structures{"the functions of a structure are the image's for the call", [] {
    int calls = 0;
    rows_allocator own{ &allocated, &released, &calls };
    char* text = rows_copy(&own, "lent");
    expect(std::string(text) == "lent" && calls == 1 && own.allocate == &allocated);
    rows_drop(&own, text);
    expect(calls == 11 && own.release == &released);
    // One the library fills in with its own: it is given back as it came.
    rows_allocator none{};
    text = rows_copy(&none, "its own");
    expect(std::string(text) == "its own" && none.allocate != nullptr);
    rows_drop(&none, text);
#ifndef _WIN32
    rows_hooks hooks{ &sunk, &calls };
    rows_watch(&hooks);
    expect(calls == 5);
    rows_watch(nullptr);
#endif
}};

UTest c_library{"what is of one C library is told to the other", [] {
    errno = 0;
    expect(rows_find("nowhere") == -1 && errno == ENOENT);
    expect(rows_find("full") == -1 && errno == ENOSPC);
    errno = EDOM;
    expect(rows_find("there") == 0 && errno == EDOM) << "a call that left no error took the program's";
    expect(rows_offset(1ll << 40) == (1ll << 40) + 4096);
    expect(rows_later(1000, 24) == 1024);
    expect(rows_channel(7) == 7);
#ifndef _WIN32
    tm day{};
    day.tm_wday = 5;
    expect(rows_weekday(&day) == 5);
#endif
}};
