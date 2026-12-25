#include <cstdio>

import std;
import acme.filter;
import openkal.plugin;

#include "blur.h"

static const Announce announce{ "order" };
constinit openkal::plugin::provides<acme::Filter, Blur<double, int>> blur;
constinit openkal::plugin::provides<acme::Store, Memory> memory;
