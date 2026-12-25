// The files a generated interface carries with it, as they lie in `support/'.
export module openkal.interface.support;

import std;

namespace {
constexpr char c_text[] = {
#embed "../support/okb_c.h"
    , '\0' };
}

export namespace okb {
std::string_view support_c() { return { c_text, sizeof c_text - 1 }; }   // okb_c.h
}
