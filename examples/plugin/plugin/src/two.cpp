#include <openkal/conn.h>
#include <openkal/env.h>
#include <cstdio>

import std;
import acme.defect;
import acme.filter;
import openkal.plugin;

#include "blur.h"
#include "defect.h"

static const Announce announce{ "two" };
constinit openkal::plugin::provides<acme::Filter, Blur<double, std::int64_t, std::int64_t>> blur;
constinit openkal::plugin::provides<acme::Store, Memory> memory;
constinit openkal::plugin::provides<acme::Defect, Broken> defect;
constinit openkal::plugin::provides<acme::Lasting, Stays> lasting;
