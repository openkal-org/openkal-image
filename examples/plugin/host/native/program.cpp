// What a program of this system that uses images states (docs/native.md): it carries none, and the process is its own.
#include <okrun.h>
#include <openkal/process.h>

extern "C" const okrun_carried okrun_program_images = { nullptr, 0 };
extern "C" const int openkal_process_lent = 1;
