# How Donald Duck: Goin' Quackers Recompiled fits together

The facts about the game and its recompilation that the code can't say on its own. CLAUDE.md points here; a
finding that explains the game's code goes here or beside that code.

- **The code.** Three sections, stored raw: the boot segment (ROM 0x1000, VRAM 0x80000400), which the IPL3 copies with
  the first MB of ROM, and the main (0x80026D80) and support (0x800F2900) segments, which the game thread reads out of
  ROM once at boot and keeps. Nothing else is code: no overlay, nothing compressed. The runtime maps the MB after ROM
  0x1000 at 0x80000400 at start, so `src/main/register_overlays.cpp` maps main and support where the game reads them.
- **Spins.** The runtime runs one game thread at a time and switches only when the running one calls into it, where a
  console's interrupts preempt any thread. The game spins in three places that wait on its controller thread: for a
  Controller Pak request to end, and each frame for the controllers' read. Each pass yields (`us.toml`). Without them
  the game freezes at boot, on the screen after it reads the pak. A new hang
  with one thread busy and every other in `osRecvMesg` is another such loop: `--stacks` finds it.
- **The idle watchdog.** The idle thread waits for the main thread's OSThread state to read libultra's
  OS_STATE_STOPPED (1) and then breaks into the game's crash handler. ultramodern keeps its own states in that field,
  where 1 is QUEUED, so the hook in `us.toml` parks the idle thread for good instead. Without it the program ends
  with 0xC0000409 a few seconds in.
- **The clock.** The game zeroes libultra's time (`osSetTime`) at boot and before each of its intro screens, which wait
  on `osGetTime`, and its engine's timers read it too. The runtime's `osGetTime` counts from the program's start, so
  the game's `osSetTime` (0x80004320, which n64sym's signatures don't name) must carry its name for the runtime to
  replace it (`tools/gen_syms.py`). Without it the launcher's time was the game's: after a minute or two there the
  intro screens and the title ended at once, and the game went from one attract demo to the next, Start included.
- **The RSP's done message.** ultramodern tells a game a graphics task's RSP work is done as RT64 starts it, which
  holds for games that keep a list's inputs until the RDP is done too. This one changes them once the RSP is done, so
  `runtime-patches/` sends the message once RT64 has read the list. Without it a slow renderer (lavapipe, a page on a
  busy host) read lists being rewritten: a crash in `RT64::Interpreter::processDisplayLists` or "Unable to find a
  matching GBI".
- **One frame a VI.** The game keys its cache of texture loads by the retrace count a frame starts in, and has one
  display list buffer, so it takes for granted that no two frames start in one VI: a console's CPU never builds them
  that fast. The recomp's does, and such a frame calls the load blocks the frame before wrote, where its own commands
  now go: textures from the wrong place, or a call to itself that RT64 follows until the page ends with Aborted(OOM).
  A hook in `us.toml` holds a frame that would start in the same count until the next retrace.
- **The sound queue.** The game's sound engine queues calls in an array of 250 with no check of its size, emptied
  as each audio frame is made and filled each retrace with the stops of finished voices. A graphics list RT64 takes
  long to read (lavapipe building a pipeline) holds back the audio task, and after about 84 retraces the queue
  overwrites the voice table after it: "Failed to find function at 0x8019B..." at the next retrace. A hook in
  `us.toml` drops what would go past its end. The music's sequence player fills its own pool of events then too, with
  the MIDI messages the game sends each retrace, and once the pool is empty the event that wakes the player each audio
  frame can't post itself again: its loop spins for good on the next audio frame (a freeze, the audio thread at a whole
  core). A hook on `alEvtqPostEvent` keeps the pool's last event for it.
- **An animation's last frame.** A talk's script gives Donald his controls back once the speaker's end-of-talk
  animation reads finished, a flag the animation player sets at its last frame. The game's own 30 frames a second
  nearly always move an animation each frame; at 60 most frames don't, and the player's quick step for such a frame
  reached the last one and set the flag, only for the full step that the people Donald talks to also take each frame
  to loop the animation and clear it before the script looked. Donald stood frozen after the talk while the speaker
  talked on. A hook in `us.toml` leaves the last frame to the full step, which sets the flag and loops a frame
  later, as at 30.
- **A scene's fog.** func_800875CC makes a fog light's multiplier and offset from its near and far distances and
  its fog's start and end, and asserts (func_8008498C, which breaks: the runtime closes the program) that far is past
  near and end past start. Rayman 2, on the same engine, has a cutscene whose script pulls the end in by growing steps,
  one of which, in a slow frame, put it past the start and closed the program. A hook in `us.toml` puts the two in
  order before the checks, which draws the scene fogged over.
- **Microcodes.** Graphics: F3DEX.NoN 1.23, which RT64 knows. Audio: `aspMain` (libultra's ABI 1), recompiled by
  RSPRecomp from `aspMain.us.toml`. librecomp's vector unit uses SSE4.1, so `RecompiledFuncs` builds with
  `-march=nehalem` on x86-64.
- **Saves.** The game saves only to a Controller Pak (libultra's `osPfs*`), so `main.cpp` declares no cartridge save
  and turns on the runtime's pak in port 1 (`controller_pak_ports`; `librecomp/src/pak.cpp`, from N64Recomp-browser's
  patches), a pak of 123 pages in `saves/controllerpak_1.mpk`, the format emulators use.
  The game reads the controllers' status for a pak first, so port 1 reports one (`main.cpp`,
  `get_connected_device_info`); with none it never leaves the save slots' screen.
  Start held at boot opens the game's Controller Pak manager, whose font the game reads with CPU loads straight from
  the cartridge's address, which the runtime doesn't map: a hook in `us.toml` decodes it from the ROM the runtime holds
  (`src/game/pak_manager.cpp`). Without it, a player pressing Start through the logos crashed the program.
  A save is a pak note named by the slot's 3-letter game name, not by its slot: func_80096F34 allocates "DONALD DUCK
  " and the name's first 3 letters (in the pak's own character codes), with the same empty extension for every slot,
  and an overwrite (func_8003D45C) deletes the slot's old note and allocates a new one under the name entered now. So two
  slots given the same name would be one note: the game itself asks "A game named AAA already exists
  on this Controller Pak. Do you want to overwrite it?", and YES replaces the other slot's save. That prompt is the
  game's own, as a console plays it, not the recompilation's; New Game's names default to AAA, BBB and CCC by slot.
  Desktop builds install the optional `pak_io.hpp` callbacks through `save_protection.cpp`. `save_store.cpp` validates
  the complete image before loading and replacing it, keeps ten valid snapshots, and holds an OS file lock
  for the game session. A damaged existing file blocks loading instead of falling through to an empty formatted pak.
  Game writes use a flushed temporary file and replace the destination without deleting it first. Allocation,
  deletion and payload-write errors restore their prior in-memory image and return `PFS_ERR_INVALID` to the game.
  Backups are made before a session, after two seconds of quiet writes and after clean shutdown. These boundaries
  are disk operations, not proof that the game has committed a completed level. See `docs/save-protection.md`.
  Imports reuse displaced-file preservation and the exclusive lock; exports validate and copy the entire pak,
  without a wrapper or memory snapshot. Default application-data paths are independent of the installed version.
- **ROM patches.** A mod's `patch.bps` replaces the stored ROM after the runtime has copied the MB after ROM 0x1000
  into memory and before the game starts. The game reads main and support out of ROM itself, and its music, sounds and
  levels as it plays, so a patch of those takes; the boot segment's (0x1000 to 0x1DDF0) doesn't, and no patch of code
  does, the code being recompiled. The *Music Repair Patch* changes the sequences and banks past 0xCC000 only and plays
  as a mod (the README says how to make one).
- **The Expansion Pak.** The game finds the runtime's 8 MB and says so at boot ("Expansion Pak detected!").
- **Input.** RecompFrontend's default bindings, but for the stick and the C buttons (`src/game/config.cpp`). Keyboard:
  WASD and the arrows the stick, as the game's PC version's arrows are, Space A, Left Shift B, Q Z, R R, E L, Enter
  Start, T/F/G/H the C buttons. A pad's D-pad moves the stick too. The game reads port 1 only: it has no mode for a
  second player, so RecompFrontend's single-player mode plays every pad and the keyboard as port 1 (`main.cpp`), not
  every controller its own port. Nothing the player presses turns the camera, which follows Donald where each level puts
  it: the C buttons play his gestures, and while any of them, L, R or Z is held the camera's matrix stays put (its
  superobject's pointer at 0x800E1E08, 0x2B8 past the engine's state as in Rayman 2, and its matrix at +0x20), in trail
  and in sidewalk. So the game has no mouse look: the General tab leaves out Mouse Sensitivity and Gyro Sensitivity.
- **The newscast's skip.** A new game opens on a newscast in Gyro's lab that the game plays through, with no button to
  skip it. The lab's script plays it when two bytes the engine keeps across levels (0x800E282C, 0x800E282D) are 0: New
  Game zeroes them, and leaving the lab or loading a save sets both to 10. General's Skip Newscast (On by default) has
  Start during the newscast set them and reload the lab, which then starts as a load of New Game's own save does, with
  Donald standing in it (`src/game/newscast.cpp`); its Original plays it through.
- **Widescreen.** RecompFrontend's Graphics tab defaults to Aspect Ratio Expand, Resolution Auto and Framerate Display;
  RT64 widens the 3D. Original (Aspect Ratio Original) is the console's 4:3. A menu's backdrop (the pause menu's swirl,
  while 0x800C0640 is set) is an opaque gradient at 4:3 over the frame's clear, a fill of the level's fog colour that
  RT64 widens to the window's edges, so a hook in `us.toml` clears black under it: without it the sides show the level's
  colour. The frame's clear (func_80082D04) fills the colour image too only where the byte at 0x800BF540 is set and the
  word at 0x800F0790 clear: in the other levels (11 of 24: Duckie Mountain's trail, thehike, brush, forest_1_b and
  forest_boss among them) it clears the depth buffer alone, their sky and scenery covering a 4:3 screen, so a wide
  picture's sides kept the frames before and the 3D drawn over them left trails. Their sky (the trail's forest, the
  city's skyline) is a picture the game draws first each frame, behind everything, through the 2D drawer: four texture
  rectangles, each a quarter of the screen at one of its corners. `src/game/widescreen.cpp` has the colour cleared too
  in a wide picture, the sides then the level's fog colour where nothing is drawn, draws that picture out to the wide
  picture's edges, scaled up evenly from the screen's middle and its top and bottom cropped, nothing stretched (RT64 stretches a rectangle only when it spans the screen, so the quarters stayed in the 4:3 middle
  with the fog's colour beside them), and widens what
  the game decides for a 4:3 screen: its culling planes, its sprites and particles (projected on the CPU to texture
  rectangles and clipped to the screen, drawn past it with RT64's extended
  GBI under a scissor `RT64_SCISSOR_INSIDE_FRAMEBUFFER` counts only to the frame's edges), its full-screen fades, that
  backdrop's gradient and its HUD, whose bars and icons (a race's timer, the rings at the top corners with the stars'
  and the lives' counts) and the counters beside them it draws from the wide picture's edges with RT64's rectangle
  alignment (a dialogue, its speaker's face and other text stay in the middle), none of them at Original. The rings are
  sprites the game parks just past the 4:3 screen's top left in Gyro's lab, where a console shows none of them, so they
  get the game's own clip and not the sprites' widening, which drew a sliver of them at the top of the picture there.
  The scene transition, a spiral of black the CPU writes into
  the framebuffer, is stretched across the picture by `RT64_STRETCH_CPU_CHANGES`, and `src/game/transition.cpp` keeps
  its map out of a framebuffer that is still shown. The spiral is written into the last frame the game drew, which RT64 also shows
  interpolated at the display's rate from copies that never see the CPU's writes, and RT64 drops a present that falls
  behind and with it its share of them: `runtime-patches/rt64-1-*` shows them, or the last frame could stand still and
  cut to black, or the spiral stop partway. The newscast that starts a new game opens behind a grey stone plate
  drawn in 3D just in front of the camera, sized to the 4:3 screen, which `RT64_STRETCH_SCREEN_COVERS` stretches across
  the picture. `CMakeLists.txt` sets all three options. `widescreen.cpp` also joins the title logo's overlapping tiles
  at every aspect, each tile's clear edge given its neighbour's texels, which upscaled showed their seams.
  Original (4:3), Expand and fixed 16:9 also determine the HUD's RT64 anchors; there is no independent HUD option.
  Obsolete saved HUD placement is ignored. The game's top/bottom overlays are independent of presentation aspect:
  Letterbox Bars Hide removes them at 4:3 too, revealing full height without stretching. Original bars restores them.
  Downsampling Quality supports Off, 2x, 4x and 8x for Original/Original 2x output; Auto matches the display instead.
- **Render to RAM.** RT64's exact copy of each frame into RDRAM, on the page too (`main.cpp` says why): the scene
  transition's spiral is the CPU's writes into the frame the RDP drew, after it is drawn, so neither off nor the copy a
  list late fits.
- **Testing.** `--boot` starts the game from the launcher's first frame once the ROM is stored (`--boot-after
  <seconds>` that long after it, as a player who leaves the launcher open), `--window <w>x<h>`
  sizes the window, `--input <file>` plays port 1 from a script of timed button states and changes of level, as the
  page's `tools/survey.js` makes them, to reach any level from a new game (`main.cpp` says the format),
  and on Windows `--stacks <seconds>` prints every thread's stack that long after start, for unattended runs and
  hangs.
  The Controller Pak save and a restart are checked by machine on the Linux build, with `saves/` and the pak behind
  symlinks: `tools/save_plan.txt` is the save run's plan (a new game in the first slot, under the name it offers) and
  `tools/load_plan.txt` the load run's after the restart (the slot's line read off the pak as the game boots, the
  pak's bytes the same until a second game is saved, written through the links).
  `tools/soak_plan.txt` plays one round of the game's menus and scenes on its Linux build, for a crash or a
  hang, Gyro's talk included (its header says how).
  `tools/answer_plan.txt` moves Donald on the trail with the stick, the keys and the D-pad, and checks the picture
  answers at once and stays where the press leaves it (its header says how).
  A plan presses nothing until the game counts retraces (0x800C0A50, which reads 0xCCCCCCCC until the game clears it
  and counts only once the boot's check for Start is past): the plans' first step on the desktop, `booted()` in
  `tools/survey.js` on the page. Start held at that check opens the Controller Pak manager (Saves), as on a console,
  where the game stands for good, its sound silent and its level never "menu", and a press every 1.5 s from the start
  of the boot met the check in about one boot of 13. The check comes 1.5-15 s into the boot, later on a busy host.

  Windows also has an opt-in `--qa-plan` runner and the portable-folder suite in `tools/qa/README.md`. It advances
  at controller reads, which continue in title/menu transitions where the 3D frame hook is inactive; level requests
  still apply at that existing frame hook. Its boot range accepts counted retraces at or past 64, excluding the
  uninitialized sentinel, before any Start input. Save display strings can be unaligned: the second slot starts ten
  bytes after the first, so word-aligned searches alone miss it. The suite checks every byte alignment and verifies
  saved notes independently through the pak's ID/inode checksums, chains and payload hashes. A read-only restart
  must preserve the whole pak; saving another slot must preserve existing note payloads. Targeted level requests
  and scripted controller input do not establish a completed playthrough or a physical-input/visual check.

## Desktop launcher lifecycle

Windows manual updates use `launcher_updates.cpp` for player-requested GitHub GETs and a copied helper role in the
same EXE, `update_package.cpp` for GitHub asset SHA-256 plus manifest/ZIP/PE validation, and `update_transaction.cpp`
for application-only replacement and rollback. The helper waits for the parent PID and matching creation time,
then rechecks the installed manifest version under the installation lock. Package entries cannot address player
data, traverse paths or follow reparse points. Native save paths and session lifetime are unchanged. The updater
does not upload, tag or publish anything. Protocol and verification scope are in `docs/windows-updates.md`.

The runtime's `recomp::start` initializes one game session; it is not reentrant. Windows retains the launcher
process, SDL window and renderer, and starts the same executable with an internal `--game-session` role. That
session creates a borderless WS_CHILD viewport reparented into the launcher's client area; there is still one
top-level window and one taskbar identity. Only the game process executes translated N64 code. Its renderer is
windowed inside the host; the host owns fullscreen and resizes the viewport. F11/Alt-Enter signal the host.

The host suspends dummy VI workloads/presents and blocks launcher input during the game. Return signals the host,
hides only the game viewport, and requests normal runtime shutdown. The original launcher is revealed immediately;
the Start action remains disabled until the previous game/save threads have ended. General/graphics/sound/control
preferences reload from the existing config paths. No ROM/pak copying or in-process global-state reset is needed.
Graphics reload substitutes the host's current window mode before callbacks apply the session's saved options;
applying the child viewport's Windowed value first would visibly toggle the retained fullscreen host.
While the host root is foreground and the viewport visible, the worker repairs native/SDL child focus if a mouse
handover focuses the parent without an activation transition. Other foreground applications and Return do not
trigger this repair.
The settings header labels the session action Return to Launcher. A pending return survives the shared graphics
Apply/Discard prompt and opens its own confirmation only after settings are closed. Prompt actions hide the old
prompt and clear both old callbacks before invoking an action, allowing another prompt to open safely.
The prompt root handles Back/Toggle (B/View or Escape) through its visible cancel choice; buttonless notifications
remain open until their operation completes.
Cancel restores settings; unapplied graphics changes resolve before the Return confirmation. Desktop quit is
forwarded to the game while it runs, and ends the host after a clean game exit. A nonzero game exit retains the
launcher with an error. A kill-on-close Job Object prevents an orphan game if the host ends unexpectedly.

The retained Windows launcher uses the optional UI-only renderer profile in `RecompFrontend-5-*`. Its small dummy
VI is presented from zeroed host RAM and the native UI is drawn at window resolution; it submits no N64 RDP fill.
The old dummy fill entered RT64's fullSync, which waits for all game ubershaders before the first menu could update.
The host clamps only its own renderer's MSAA, downsampling and precision; saved preferences and the game worker's
renderer retain their selected quality. Background shader creation and shutdown still have their normal lifetime.
`--startup-smoke` exits three seconds after the first launcher UI update; `GQ_LAUNCHER_FULL_QUALITY=1` is an opt-in
comparison path. Startup milestones distinguish renderer setup from the first UI update; they exclude OS loader time.

The Windows worker mirrors its host's activation with native focus and WM_ACTIVATE. SDL 2.30.3's stock
WIN_UpdateFocus accepts only the foreground top-level HWND, so a WS_CHILD viewport can receive key events
while its polled keyboard state remains unfocused. The pinned SDL runtime build applies
`cmake/sdl2-embedded-focus.cmake`: a child also qualifies when it has native keyboard focus and shares the
foreground root window. Ordinary top-level focus behavior is unchanged. The host's event filter blocks direct
input shortcuts as well as queued UI events while the game runs, preventing hidden launcher settings from
opening behind it. `GQ_TRACE_GAME_INPUT=1` logs event/polled/N64 input changes for diagnosis; it is off by default.

SDL 2.30.3's `SDL_SetEventFilter` discards its pending event queue. Joystick initialization queues
`SDL_CONTROLLERDEVICEADDED` for pads already connected; the session host and RT64 install their filters later,
before the frontend necessarily opens them. SDL can therefore report a controller while no controller state is
registered for gameplay or menus. Both sites use `RT64::SetSDLEventFilterPreservingEvents` from `rt64-3-*` to drain
and restore pending events around filter replacement. The callback chain and active-host input gate are retained.
`--controller-check` uses SDL's virtual gamepad and the real frontend/profile path to exercise startup connections,
buttons/axes, D-pad movement, UI events, releases and reconnects in a fresh portable folder without saves.

Windows uses the same executable path, an encoded mod-mode argument, native event handles and CreateProcessW
without a shell or inherited handles. Game and launcher diagnostics use separate session/launcher log files.
They live under LocalAppData/GoinQuackersRecompiled/logs, or a portable release's logs/ directory.
Direct diagnostic `--boot` runs retain their original single-process behavior. Linux retains its previous
restart-based return using posix_spawn; this Windows viewport host is not an Android or Linux UI implementation.

Launcher animation uses display-frame callbacks with elapsed-time transforms. Anchors change only on viewport
resize; ROM/config/controller labels poll at 4 Hz and change only when their data changes. A suspended/hidden menu
does not advance its animation clock by the entire hidden interval. `GQ_PROFILE_LAUNCHER=1` enables bounded
CPU/cadence summaries; normal operation does not collect those samples.

The desktop launcher streams the owner-supplied theme through RT64's pinned stb_vorbis decoder on a sleeping
audio thread. It mixes the synthesized UI effects into 20 ms float32 chunks on the existing 48000 Hz stereo SDL
queue, bounded to about 80 ms of queued output. No full-track PCM buffer, second device or decoder DLL is needed.
Sound's Launcher Music Volume is independent of the SFX switch and also follows Main Volume. The host's main
event loop suspends/clears launcher audio as a session begins, even while launcher rendering is suspended. The
first game-audio submission also suspends it for direct/single-process boots. Repeated inactive updates never clear
game-owned samples. The stream retains its position on return and fades in over 50 ms. Game workers do not open
the theme. A missing or incompatible theme logs a warning and retains UI effects. Web playback is unchanged.
The duck uses an original procedural reed call with falling pitch, nasal formants and breath noise. Its mono PCM is
created once when launcher audio initializes, then mixed through the existing queue. Duck clicks restart one voice,
without a second confirmation tone. SFX off and Main Volume apply; muting only theme music retains the quack.

Mouse, keyboard and controller remain enabled together. The last actual menu interaction controls cursor visibility
and button hints only. Focus mode changes before dispatch so switching device does not cancel a mouse-down or lose
the first controller activation. Controller menu keys receive key-up events; only directions repeat. Stick navigation
stores the pressed direction and releases it on neutral (the neutral sample's sign cannot identify Up or Left).
A stick held across a menu transition must centre before navigating the next menu. Gameplay continues to combine
keyboard and controller profiles; this does not add a free mouse camera to the original fixed-camera game.

Controller navigation uses steady focus borders distinct from mouse hover. The frontend's custom direction search
previously bypassed explicit string navigation targets; it now resolves a visible, enabled, focusable target before
its spatial/tree fallback. Default keyword navigation values retain the existing fallback behavior. Launcher routes
wrap its main choices and connect its header controls. Navigation names for diagnostics use `data-menu-name`;
private resource IDs must remain intact because event and focus lookup depend on them. Context resource lookup
checks the resource kind before casting: styles and elements share the pool.

Radio focus selects a choice directly in controller/keyboard mode. Calling the press callback from focus would
re-enter focus and loop. Sliders give continuous ranges a bounded directional step. The launcher restores its last
valid selection after settings closes and device switching retains valid focus. Choice prompts keep their safety
autofocus instead. Shoulder-tab changes retain their requested destination through Apply/Discard; Back closes
settings one step and Start applies confirmed dirty settings even from a tab header. Hints format actual active
profile bindings and update with the input mode. Only exact old stock controller Back/Apply bindings migrate to
B/Start; custom profiles and N64 gameplay mappings remain intact.

An optional completed-UI-frame observer supports `--controller-menu-check` without changing normal input. The
explicitly marked disposable portable-folder test attaches its own SDL virtual pad in the host and worker, checks
real RmlUi focus/config transitions, returns through the actual session menu and verifies the retained host/window.
Its Python runner restores test config JSON and requires an unchanged pak. Coverage and limits are recorded in
`docs/controller-menu-polish.md`.
