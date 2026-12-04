# SDL 2.30.3's foreground-window test excludes an embedded WS_CHILD viewport.
# Keep ordinary window behavior, and accept a focused child of the active host.
set(path "${SOURCE_DIR}/src/video/windows/SDL_windowsevents.c")
file(READ "${path}" source)
set(before "    SDL_bool has_focus = (GetForegroundWindow() == hwnd) ? SDL_TRUE : SDL_FALSE;")
set(after [=[    /* GoneQuackers: an embedded SDL viewport shares its top-level host's
       activation, while retaining native keyboard focus in this thread. */
    HWND foreground = GetForegroundWindow();
    SDL_bool has_focus = (foreground == hwnd ||
        ((GetWindowLongPtr(hwnd, GWL_STYLE) & WS_CHILD) && GetFocus() == hwnd &&
         GetAncestor(foreground, GA_ROOT) == GetAncestor(hwnd, GA_ROOT))) ? SDL_TRUE : SDL_FALSE;]=])
string(FIND "${source}" "${after}" already_patched)
if(already_patched EQUAL -1)
    string(FIND "${source}" "${before}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "SDL embedded-focus patch does not match the pinned source")
    endif()
    string(REPLACE "${before}" "${after}" source "${source}")
    file(WRITE "${path}" "${source}")
endif()
