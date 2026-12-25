/* For programs of one system: no other can include it. The package does not state which headers are its interface,
 * so they are those that compile, and this one is left out. */
#ifndef ROWS_WINDOWS_H
#define ROWS_WINDOWS_H
#include <windows.h>
HWND rows_window(void);
#endif
