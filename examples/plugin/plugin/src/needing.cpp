// A plugin that needs another image (examples/needed/lib.c), as one needs a run-time that is installed apart from it.
#include <cstdio>

import std;
import acme.filter;
import openkal.plugin;

#include "blur.h"

extern "C" long twice(long);

struct Needing : Blur<double, int> {
    int add(int first, int second) const override { return static_cast<int>(twice(first + second)); }
};
constinit openkal::plugin::provides<acme::Filter, Needing> needing;
