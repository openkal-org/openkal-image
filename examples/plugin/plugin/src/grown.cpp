#include <openkal/conn.h>
#include <openkal/env.h>
#include <cstdio>

import std;
import acme.defect;
import acme.filter;
import openkal.plugin;

#include "blur.h"
#include "defect.h"

struct Wider final : Blur<double, int> {
    int radius() const override { return 3; }
};

static const Announce announce{ "grown" };
constinit openkal::plugin::provides<acme::Filter, Wider> blur;
constinit openkal::plugin::provides<acme::Store, Memory> memory;
constinit openkal::plugin::provides<acme::Defect, Broken> defect;
constinit openkal::plugin::provides<acme::Lasting, Stays> lasting;
