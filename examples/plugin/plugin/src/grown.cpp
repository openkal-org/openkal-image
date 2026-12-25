#include <cstdio>

import std;
import acme.filter;
import openkal.plugin;

#include "blur.h"

struct Wider final : Blur<double, int> {
    int radius() const override { return 3; }
};

static const Announce announce{ "grown" };
constinit openkal::plugin::provides<acme::Filter, Wider> blur;
constinit openkal::plugin::provides<acme::Store, Memory> memory;
