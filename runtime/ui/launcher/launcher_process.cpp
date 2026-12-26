// Orbitals Together's own child processes for the start screen (declared in common_config.h): launcher_setup.cpp is
// shared with MKW Together (sinedgiveaways/bibliotheque-commune), which has its own (launcher_proc.cpp).
// SDL_CreateProcess(args, pipe) for the launcher's Python tools, without a console window on Windows: Python is a
// console program and the launcher has no console, so each tool opened a black window that closed at once (the owner's
// video of 27/11/2026: two at the start screen, lastrun.py and update.py). pipe: stdin and stdout to us, as
// SDL_CreateProcess; else the child inherits our standard handles.
#include <SDL3/SDL.h>

#include "ui/launcher/launcher_setup.h"

SDL_Process *launcher_process(const char *const *args, bool pipe) {
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_ProcessIO io = pipe ? SDL_PROCESS_STDIO_APP : SDL_PROCESS_STDIO_INHERITED;
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, io);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, io);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_INHERITED);
#ifdef _WIN32   // CREATE_NO_WINDOW (gfx_shader_auto.c does the same; SDL 3.4 still reads the exit code). SDL makes the
                // inherited handles NULL then, which loses nothing: a windows-subsystem exe has no standard handles.
                // Elsewhere background detaches the child, and there is no console window to hide
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
#endif
    SDL_Process *p = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    return p;
}
