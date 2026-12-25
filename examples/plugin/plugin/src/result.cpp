#include <cstdio>

import std;
import acme.filter;
import openkal.plugin;

#include "blur.h"

static const Announce announce{ "result" };
constinit openkal::plugin::provides<acme::Filter, Blur<double, long long>> blur;
constinit openkal::plugin::provides<acme::Store, Memory> memory;
