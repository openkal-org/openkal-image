#include <okrun.h>
#include "../entered.h"

Entered::Entered() : state(okrun_call_enter()) {}
Entered::~Entered() { okrun_call_leave(state); }
