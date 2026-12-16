#include "game.h"
#include "platform/smoke.h"

#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOUSER
#define NOGDI
#include <windows.h>
#endif

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--smoke-test")) return smoke_test();
#ifdef _WIN32
    // Let Setup wait for a normal exit and the final autosave. The OS closes
    // the handle when this process exits, including on an abnormal exit.
    CreateMutexW(NULL, FALSE, L"BikiniBottom.win-x64.Running");
#endif
    return run_game();
}
