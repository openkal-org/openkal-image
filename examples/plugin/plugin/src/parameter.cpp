#include <cstdio>

import std;
import acme.filter;
import openkal.plugin;

#include "blur.h"

static const Announce announce{ "parameter" };
constinit openkal::plugin::provides<acme::Filter, Blur<float, int>> blur;
constinit openkal::plugin::provides<acme::Store, Memory> memory;
