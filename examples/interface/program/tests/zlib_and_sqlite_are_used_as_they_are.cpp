// Two libraries of the index as images: zlib by the test it has of its own, SQLite by what its users call.
#include <sqlite3.h>
#include <zlib.h>
#include <stdio.h>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
import mcpplibs.mtest;

using namespace mcpplibs::mtest;

// `remove' and not `std::remove': clang 23 does not end on the latter in a file that imports a
// module which imports `std' for itself (mcpp#1027).

extern "C" int zlib_example(int argc, char** argv);

UTest example{"zlib's own test", [] {
    std::string name = "example", file = "interface-example.gz";
    char* argv[] = { name.data(), file.data(), nullptr };
    expect(zlib_example(2, argv) == 0);
    remove(file.c_str());
}};

UTest formats{"a compressed file is written by a format", [] {
    gzFile f = gzopen("interface-format.gz", "wb");
    expect(fatal(f != nullptr));
    expect(gzprintf(f, "%s=%d;%.1f\n", "answer", 42, 0.5) == 14);
    expect(gzclose(f) == Z_OK);
    char back[32] = {};
    f = gzopen("interface-format.gz", "rb");
    expect(gzgets(f, back, sizeof back) != nullptr && std::string(back) == "answer=42;0.5\n");
    gzclose(f);
    remove("interface-format.gz");
}};

namespace {
std::string logged;
void on_log(void*, int code, const char* text) { logged = std::to_string(code) + " " + text; }
int add(void* sum, int, char** values, char**) { *static_cast<int*>(sum) += std::atoi(values[0]); return 0; }
void twice(sqlite3_context* c, int, sqlite3_value** v) { sqlite3_result_int64(c, 2 * sqlite3_value_int64(v[0])); }
int freed;
void gone(void* p) { ++freed; std::free(p); }
}

UTest sqlite{"SQLite calls the program and is configured by it", [] {
    expect(sqlite3_config(SQLITE_CONFIG_LOG, &on_log, nullptr) == SQLITE_OK);
    expect(std::string(sqlite3_version) == SQLITE_VERSION && std::string(sqlite3_libversion()) == SQLITE_VERSION);
    sqlite3* db = nullptr;
    expect(fatal(sqlite3_open(":memory:", &db) == SQLITE_OK));
    expect(sqlite3_exec(db, "create table t(a); insert into t values (1),(2),(39);", nullptr, nullptr, nullptr) == SQLITE_OK);
    int sum = 0;
    expect(sqlite3_exec(db, "select a from t", &add, &sum, nullptr) == SQLITE_OK && sum == 42);
    expect(sqlite3_create_function(db, "twice", 1, SQLITE_UTF8, nullptr, &twice, nullptr, nullptr) == SQLITE_OK);
    sqlite3_stmt* s = nullptr;
    expect(fatal(sqlite3_prepare_v2(db, "select twice(sum(a)) + ?1, ?2, ?3 from t", -1, &s, nullptr) == SQLITE_OK));
    sqlite3_bind_int(s, 1, 16);
    // The two values that stand for a function, and a function.
    expect(sqlite3_bind_text(s, 2, "transient", -1, SQLITE_TRANSIENT) == SQLITE_OK);
    expect(sqlite3_bind_blob(s, 3, std::malloc(8), 8, &gone) == SQLITE_OK);
    expect(sqlite3_step(s) == SQLITE_ROW && sqlite3_column_int(s, 0) == 100);
    expect(std::string(reinterpret_cast<const char*>(sqlite3_column_text(s, 1))) == "transient");
    sqlite3_finalize(s);
    expect(freed == 1);
    int on = 0;
    expect(sqlite3_db_config(db, SQLITE_DBCONFIG_ENABLE_FKEY, 1, &on) == SQLITE_OK && on == 1);
    sqlite3_log(3, "%s %d %d %d %d %g %d %s", "words", 1, 2, 3, 4, 0.5, 5, "end");
    expect(logged == "3 words 1 2 3 4 0.5 5 end") << logged;
    char* text = sqlite3_mprintf("%q|%lld|%Q|%.3f", "it's", 1ll << 40, "q", 1.25);
    expect(std::string(text) == "it''s|1099511627776|'q'|1.250") << text;
    sqlite3_free(text);
    sqlite3_temp_directory = sqlite3_mprintf("%s", "elsewhere");
    expect(std::string(sqlite3_temp_directory) == "elsewhere");
    sqlite3_free(sqlite3_temp_directory);
    sqlite3_temp_directory = nullptr;
    expect(sqlite3_close(db) == SQLITE_OK);
}};
