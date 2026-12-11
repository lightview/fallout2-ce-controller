#include "win32.h"

#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#ifndef _WIN32
#include <unistd.h>
#endif

#include "main.h"
#include "platform_compat.h"
#include "svga.h"
#include "window_manager.h"

#if __APPLE__ && TARGET_OS_IOS
#include "platform/ios/paths.h"
#endif

namespace fallout {

// 0x51E444
bool gProgramIsActive = false;

#ifdef _WIN32
HANDLE GNW95_mutex = nullptr;
#endif

int main(int argc, char* argv[])
{
    int rc;

#if _WIN32
    GNW95_mutex = CreateMutexA(0, TRUE, "GNW95MUTEX");
    if (GetLastError() != ERROR_SUCCESS) {
        return 0;
    }
#endif

#if __APPLE__ && TARGET_OS_IOS
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    chdir(iOSGetDocumentsPath());
#endif

#if __APPLE__ && TARGET_OS_OSX
    // CE: Prefer a base path that actually contains the game data. SDL's
    // base path is not always the executable directory (e.g. when the bundle
    // is launched directly), which silently breaks data file lookup.
    {
        bool found = false;
        char* basePath = SDL_GetBasePath();
        if (basePath != nullptr) {
            char probe[COMPAT_MAX_PATH];
            snprintf(probe, sizeof(probe), "%smaster.dat", basePath);
            if (access(probe, F_OK) == 0) {
                chdir(basePath);
                found = true;
            }
            SDL_free(basePath);
        }

        if (!found) {
            char exe[COMPAT_MAX_PATH];
            if (realpath(argv[0], exe) != nullptr) {
                char* slash = strrchr(exe, '/');
                if (slash != nullptr) {
                    *slash = '\0';
                    chdir(exe);
                }
            }
        }
    }
#endif

#if __ANDROID__
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    chdir(SDL_AndroidGetExternalStoragePath());
#endif

    if (SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        return EXIT_FAILURE;
    }

    atexit(SDL_Quit);

    SDL_ShowCursor(SDL_DISABLE);

    gProgramIsActive = true;
    rc = falloutMain(argc, argv);

#if _WIN32
    CloseHandle(GNW95_mutex);
#endif

    return rc;
}

} // namespace fallout

int main(int argc, char* argv[])
{
    return fallout::main(argc, argv);
}
