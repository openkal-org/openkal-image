// The files a generated interface carries with it, as they lie in `support/', and what the
// generator asks a library's compiler with.
export module openkal.interface.support;

import std;

namespace {
constexpr char c_text[] = {
#embed "../support/okb_c.h"
    , '\0' };
constexpr char class_text[] = {
#embed "../support/okb_class.hpp"
    , '\0' };
constexpr char cxx_text[] = {
#embed "../support/okb_cxx.hpp"
    , '\0' };
constexpr char probe_text[] = {
#embed "../support/okb_probe.hpp"
    , '\0' };
}

export namespace okb {
std::string_view support_c() { return { c_text, sizeof c_text - 1 }; }               // okb_c.h
std::string_view support_class() { return { class_text, sizeof class_text - 1 }; }   // okb_class.hpp
std::string_view support_cxx() { return { cxx_text, sizeof cxx_text - 1 }; }         // okb_cxx.hpp
std::string_view support_probe() { return { probe_text, sizeof probe_text - 1 }; }   // okb_probe.hpp
}
