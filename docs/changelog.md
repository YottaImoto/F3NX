# Changelog

One entry per port of the ultimate base, by number. Each port's full row (its source port and commit, the evidence,
how it was tested here, its switch) is in [ultimate-fixes.md](ultimate-fixes.md); the switches that are off by
default are in [off-by-default.md](off-by-default.md).

Ports 1-43 are the first round: the universal fixes of the other ports' renderers, sorted by area in the README's
"What's in it" table and listed in ultimate-fixes.md. From port 44 on:

- On the console the base first cost Ridge Racer 6 4.1 ms of GPU a frame against its own build, at the same frame rate
  but with no headroom left. Port 44 gives 3.2 ms of it back (its game passes at its own build's times), and port 45 (the
  depth decompress only for a read) 0.5 ms more. 0.4 ms, in the game-gamma ramp's present, is still open.
- Port 46 (sasrt-nx, from a console crash) puts the SDK's input system under one lock: a game that reads its
  controllers from more than one thread could free the device list twice.
- Ports 47 and 48 (rr6-nx) take the locks out of Renut's object lookups and shorten the guest clock's read. On the
  console they took Ridge Racer 6's drawing thread from its limit (42-48 fps while racing) to 60 fps with time to spare.
- Port 49 brings sasrt-nx's three GPU rounds (45 items, each with its own key and A/B target). In Ridge Racer 6 they
  take 0.4-0.9 ms of GPU a frame (13.6 -> 13.2 racing); in sasrt-nx's game 68 -> 47 ms. The optimiser passes act once a
  game's shader package and DKSH cache are made again.
- Port 50 is sasrt-nx's fourth GPU round: memexport draws drawn with the rasterizer off no longer go through the
  point-sprite geometry shader, and their export windows are read from the constant buffer. sasrt-nx's game went from
  46.6 to 38.8 ms of GPU a frame; games without memexport draws (Ridge Racer 6) are unchanged.
- Port 51 is sasrt-nx's fifth GPU round (its pixel-identical items): a texture fetch's sign, gamma and exponent
  conversions become constants of the draw, so each pixel shader keeps only the conversions its textures use (sasrt-nx:
  -3.9 ms of GPU a frame; Ridge Racer 6, whose fetches are nearly all plain, flat). It also fixes the DKSH cache tool,
  which read the pipeline list 4 bytes off since the first round.
- Port 52 is what was left of sasrt-nx's changes for any game: dynamic resolution that steps down only when the GPU, not
  the CPU, holds the frame (and any range on the Switch), SMAA after a composite with more than one target, the depth
  restore's whole clear, and a 1 s grace before a controller HID reports absent is disconnected for the game.
- Port 53 makes the CPU time a frame the game thread's own work: the frame cap's sleep and the display pacing's wait
  count as waits, so the FPS overlay's CPU figure and port 52's dynamic resolution see the game's real load.
- Port 54 is sasrt-nx's render-thread round: the EDRAM depth restore's source found from each depth target's own few
  candidates instead of two scans of every target a draw, memory-export seeds written into CPU-cached memory, two
  per-draw counters inlined, and A/B lines that give draws a frame and microseconds a draw.
- Port 55 is feedingfrenzy2-nx's SDK fixes: controllers 2 to 4 sign in as guests when a game opens the sign-in screen,
  players 3 and 4 get their own button maps, the leaderboard calls fail safely, the exit no longer crashes, freed memory
  reads as zeros when it is used again, and five opt-in VMX accuracy keys for the code generator.
- Port 56 is mk9-nx's fixes and ds3-nx's polling back-off: faster physical allocations at loads, fallbacks for a rare
  boot hang, audio that keeps going when the output stalls, a fix for huge stray triangles, one-pass shader compiles
  while a draw waits, the first controller to press Start as player 1, and polling threads that sleep instead of
  spinning a core.
- Port 57 is ds3-nx's SDK fixes: the time a console spends asleep or at HOME no longer reaches the game as one huge
  frame, package reads are one at a time, XMA audio no longer replays sound it has played, modules are found by file
  name when a game remaps its paths, and multi-disc games can take the disc swap over.
- Port 58 is SASRT's memory round: a governor that watches the Switch's free memory and gives caches, idle render
  targets, kept thread stacks and GPU memory back before it runs out (SASRT's docked races went from crashing to
  1,080-1,220 MB of CPU-side heap in use, from 1,526), and the fix for a pipeline shortcut that could draw with the
  previous draw's specialised pipeline (SASRT's broken octopus).
- Port 59 turns controller rumble on by default (the game's own vibration, HD rumble on the Switch's controllers;
  `input_rumble = false` turns it off) and brings two small fixes from LostOdysseyRecomp: texture descriptors made once
  per view, and multiple-object waits without heap allocations.
- Port 60 takes port 56's first-press player swap back out (`input_first_press_is_player1`): the players follow the order
  the controllers connected in again. Ridge Racer 6's Multi Battle found no second controller with it.
- Port 61 lets a game file sit on the card packed as `NAME.lz4b` (LZ4 in 256 KB blocks), read as `NAME`. The ultimate
  installer packs the files a port names; Katamari's archives go from 2.1 GB to 0.9 GB.
- Port 62 stops a release NRO with the web installer's shader package beside it from logging a false "no GLSL package"
  error.
- Port 63 keeps port 04 (a slot after SetTexture(NULL)) to fetches of the same data, so a resolve's texture is not remade
  for other data (Viva Pinata: 64 "[flash] ... dropped" lines in a 200 s run, now none).
- Port 64 is sasrt-nx's GPU hang fix: with dynamic resolution, a texture over a depth resolve is made again when its size
  no longer matches, and image copies and resolves never write past an image.
- Port 65 makes a thread blocked on an event sleep on an address on the Switch, so a woken thread no longer holds the
  event's mutex before it runs (SASRT's main thread spent 5.6 % of its time waiting there; now 0 %).
- Port 66 fixes the PC build's intermittent crash at start in the FPS overlay (the app's dialogs drew before Renut's overlay
  had begun its first frame).
- Ports 67-69 are blur-nx's fixes: the replay inheritance no longer reads and writes past its bit array (67), XenosRecomp
  translates vertex shaders with two bindings (68), and a new port's first builds and runs no longer stop at the path
  wizard, a missing generated/hot, switch_shaders.ps1's stderr or a stale PCH (69).
- Port 70 lets machine copies take in functions with guest atomics (sasrt-nx): each atomic stays as it is, and the guard's
  comparing forms stop before it. A game gets more copies when it remakes its bulk list; retrain its PGO profile after.
- Ports 71-74 are sasrt-nx's machine-copy round, every optimisation on: the SDK's small helpers forced inline and
  setFromMask in NEON (71); VMX's estimates and multiply-add in their faster AArch64 forms, not bit-identical but no
  further from the 360 than before (72); NEON idioms of the generated code (73); and ten copy-generator ideas (74).
  The copies' code changes: retrain a game's PGO profile after them.
- Port 75 is sasrt-nx's renderer formats batch: 2_10_10_10 in the console's own 10:10:10:2 layout, EDRAM formats 10
  and 12 no longer RGBA8, 32-bit float textures point-sampled, and a log of the formats a session makes.
- Port 76 is blur-nx's renderer fixes (keys 211-221): EXPAND / FLOAT resolve aliases, partial resolves that keep
  their destination, occlusion queries answered (a game hooks its own GetData), stack-held surface headers, the
  resolve exponent bias, the EDRAM inherit and more; Viva Pinata's fade mask to recheck (key 218).
- Port 77 is the rule for keys that break a game's picture: off in the base by default, on in the toml of the game
  that needs them (Blur's 218 and Halo 3's replay inherits so far). docs/off-by-default.md lists every switch that
  is off by default, why, and what is known of its speed.
- Port 78 builds the machine copies' guard forms only into guard / verify builds (Katamari's Switch NRO 11 MB
  smaller; tools/build_switch_guard.bat for a Switch guard build), and makes tools/switch_hot_bulk.py leave small
  copies out of a remade bulk list.
- Port 79 keeps emptied render-target memory blocks for the next targets (sasrt-nx: a dynamic-resolution step
  no longer makes ~33 blocks in one frame; its worst frames per window 108 -> 59 ms).
- Port 80 lets a submit clean the upload ring's range in progress itself instead of waiting for the cleaner thread
  (sasrt-nx: no more 280-350 ms render-thread waits at its race start).
- Port 81 puts the machine copies in place of their generated functions on the Switch (sasrt-nx: no hooks, the copies
  inlinable, its game thread 4 % faster and the NRO 4 MB smaller); their keys, the guard and A/B 70 need a hooked
  build (tools/build_switch_guard.bat, IN_PLACE=OFF, the PC), and the in-place form has its own PGO profile
  (pgo-inplace/). sasrt-nx's guide to hand and machine optimising is
  [docs/hand-and-machine-optimising-guide.md](hand-and-machine-optimising-guide.md).
- Port 82 adds sasrt-nx's GPU rows 1, 2 and 4, marked untested (exact by construction; a 10 s log line counts
  what each one did; Katamari hits row 1, with the same frames on and off). Port 83 adds
  tools/profile_breakdown.py (a console stack profile per thread, against the build's map).
- Port 84 turns the bulk copies' link-register elision off by default (vivapinata-nx's guard found it
  differing between a copy's two forms).
- Port 85 takes blur-nx's vector-lane reads: an `stvewx` / `stvehx` lane picked by its address is read from
  the register instead of through the stack (the A57 cannot forward that load); a start-up self-check
  and an SDK test check every lane. input_script takes LT and RT.
- Port 86 turns Blur's EDRAM inherit (key 220) off by default: on the console it drew garbage tiles over Viva
  Pinata's title (blur-nx turns it on).
- Port 87 replays a command buffer a game runs once per predicated tile once for every tile
  (vivapinata-nx's tiles once: -3.74 ms of GPU a frame in its garden on the console).
- Port 88 skips or copies a multisampled resolve of a target unchanged since its last resolve
  (vivapinata-nx: two of its four 2D-engine blits a frame gone, -0.14 ms of GPU).
- Port 89 puts the SDK's OBJECT libraries (audio, core, file system, input, UI) in the Switch LTO and
  PGO too, four files kept out (sasrt-nx: process CPU -0.7 %, render thread -1.9 %).
- Port 90 takes blur-nx's CPU batches 1 and 2: vector conversions, shifts, prefetches and zeroing in
  fewer instructions, grouped card checks, NoteSetWords and the XMA sweep faster (blur-nx's console:
  16.6 -> 18.3 fps). Two of them change the code generator: run a code generation
  (`tools/codegen.ps1`) and `python tools/post_codegen.py` after it.
- Port 91 applies the game's gamma ramp at scan-out from a table (two fetches a pixel instead of three;
  vivapinata-nx: -0.60 ms a frame), port 92 simplifies the fetches through sampler index + k
  (tools/deko3d_glsl_opt.py's samplerk: a shader package made again takes it).
- Port 93 takes sasrt-nx's exact items from its batches C and D the base has the code for: the critical
  section's leave as a raw export, replay and capture prefetches, the render scale's factor and
  coordinates without divisions, pooled held exports.
- Port 94 takes vivapinata-nx's shader round: the fetch folding on vertex shaders too, a fetch's texel step at
  1x without its scale chain, the vertex fetch types for every draw (vivapinata-nx: -8.13 ms of GPU a
  frame with port 92). Take it with a shader package made again (tools/switch_shaders.ps1).
- Port 95 (from vivapinata-nx) makes Renut's early alpha test optional per game (`vivapinata_shader_noearly`, off;
  A/B 151 on the console says which shaders gain, tools/noearly_keep.txt keeps the others' test). Take it with a shader package made again (tools/switch_shaders.ps1).
- Port 96 rounds the single-precision fused multiply-adds (fmadds and kin) once, as the Xenon does, instead of
  a double fused multiply-add rounded again to single; chains stay in float registers (blur-nx: CPU 190 -> 184
  ms a frame). On by default (CMake BLUR_FMADDS_SINGLE); it needs the code generated again (tools/codegen.ps1,
  then tools/post_codegen.py).
- Port 97 turns pacman-nx's vblank display sync off by default (`pacman_vblank_display_sync`): it fixed
  pacman-nx's input lag at full speed but cost blur-nx 15-18 % of its frame rate at 18-21 fps with no latency
  gain. A game at the refresh rate that wants it turns it on in its toml (docs/off-by-default.md).
- Port 98 fixes the specialised pipelines in an in-run A/B's off half (A/B 15-17): each draw made a job it
  never matched (vivapinata-nx: 153 thousand jobs in 13 minutes, the off halves at 1.5-10 fps).
- Port 99 (from vivapinata-nx) moves a pixel shader's final alpha test up to right after what it needs, so a
  discarded pixel skips the colour arithmetic (`vivapinata_shader_earlykill`, on; the same pixels). Take it with a shader package made again (tools/switch_shaders.ps1).
- Port 100 (from dishonored-nx) declares `invariant gl_Position` in every vertex shader, so depth-equal passes
  drawn with different vertex shaders cover the same pixels (Unreal Engine 3's bright silhouette edges). Take it with a shader package made again (tools/switch_shaders.ps1).
- Port 101 (from dishonored-nx) converts only the committed part of a vertex stream or fetch copy and zeros the
  rest, where a range past the game's allocation faulted the render thread (Switch).
- Port 102 (from dishonored-nx) lets XenosRecomp translate a vertex shader that exports to an interpolator its
  table does not list (an assert or a crash before). Take it with a shader package made again (tools/switch_shaders.ps1).
- Port 103 (from dishonored-nx) applies the guest core layout from each thread at its own next wait instead of
  re-masking running threads, the cause of the first-Swap hangs that keep `banjo_renut_core_layout` off.
- Port 104 (from dishonored-nx) watches a tiled texture uploaded with an all-zero level until the game streams
  its data in, then uploads it again (Dishonored's black walls and heads at a distance).
- Port 105 (from dishonored-nx, sa2-nx's) feeds Renut's render thread from a lock-free ring instead of a vector
  under a mutex (`dishonored_renut_lockfree_queue`; sa2-nx: the queue's locks 0.83 -> 0.18 ms of the game thread).
- Port 106 (from dishonored-nx) clamps a pixel shader's output into a 7e3 target to the 7e3 range, as the Xenos
  stores it (`dishonored_renut_clamp_7e3`; constant 990, sasrt_words[7] bits 28-31). Take it with a shader package made again (tools/switch_shaders.ps1).
- Port 107 (from blur-nx's CPU batch 3) reads dcbz's block check once, rounds frsp with one range test and
  uses the plain single-precision forms where both operands are proven single. Take it with a code generation.
- Port 108 (from blur-nx) stops leaf_dead_stores counting functions named only in the promotion and draft lists
  as address-taken, so their copies write back only what callers read.
- Port 109 (from blur-nx) adds `switch_thread_priorities` and `switch_thread_cores`: per-thread host priorities
  and core masks by thread name, for A/Bs (empty by default).
- Port 110 (from blur-nx) makes a mutant released before its native object exists fail as not owned instead
  of crashing.
- Port 111 records blur-nx's batch 3 notes: the XMA frame cache size per game, and the two PGO options it
  tried and does not use (docs/building.md).
- Port 112 makes each guest thread's host stack 8 MB by default (16 before; `switch_guest_stack_mb`: a game
  with a deep recursion sets 16 in its toml).
- Port 113 (from vivapinata-nx) makes difftest_game.py read `--cbset`, adds `--texalias` / `--texcopy`, and
  removes each run's temp folder when it ends.
- Port 114 (from vivapinata-nx) adds `renut_gpu_profile_counters`: pixels shaded and Zcull's words beside each
  GPU profile line (deko3d, off).
- Port 115 (from vivapinata-nx) can leave out multisampled depth resolves nothing reads until something does
  (`vivapinata_depth_resolve_skip_unread`, off: not exact in principle).
- Port 116 marks Katamari's `disable_msaa` as not read (`msaa_level` sets the samples).
- Port 117 takes a home-network address out of `log_network`'s help text.
- Port 118 makes MSAA off (`msaa_level` 1) and SMAA on (`banjo_renut_smaa`) the base's defaults; a game lists its
  final composite shader in `banjo_renut_smaa_after_ps` for SMAA to run.
- Port 119 (sasrt-nx's, from vivapinata-nx) lets dynamic resolution step up when the next height has 1 ms of room,
  one step at a time, with a grid of heights per mode.
- Port 120 (from blur-nx) adds `audio_xma_kick_without_lock` (off): an XMA kick no longer waits for a decode in
  progress (Blur's console +5.9 % fps); the XMA frame cache can go up to 512 MB.
- Port 121 (sasrt-nx's batch CC2) gives the machine copies whole-program register liveness with the vector
  registers and forwards stack stores into vector loads (sasrt-nx: -2.5 % CPU). Check a game's convention with
  tools/cc_entry_census.py and cc_exit_census.py, and take it with a code generation.
- Port 122 (sasrt-nx's) makes tools/pgo_merge.py refuse a folder of streams from more than one build.
- Port 123 (from blur-nx) adds CG-13, all guest float code in one flush mode (`BLUR_FPCR_ONE_MODE`, OFF: not
  bit-exact for scalar denormals; Blur's console +4.6 % fps), and its census.
- Port 124 (from blur-nx) counts every promoted call target as address-taken in leaf_dead_stores.
- Port 125 (from blur-nx) turns the user clip slot off for pipelines that write no clip distance (Renut's host
  passes on deko3d; not Blur's black band, which is its race intro: port 154).
- Port 126 adds tools/switch_remote.py (sys-botbase and sys-ftpd-light, the port's own SD folder only, no delete)
  and the porting guide's appendices on the console and RenderDoc.
- Port 127 (from blur-nx) keeps the console's EDRAM tricks working when `msaa_level` lowers a target's samples
  (port 118's default of 1): the sample-grid resolve, the EDRAM inherit, alpha to coverage with the game's own
  alpha test, and the depth restore's candidates go by the console's sample count.
- Port 128 (from blur-nx) lets SMAA run on RGBA16F composite targets (Blur's float composite).
- Port 129 (sasrt-nx's finding) makes port 45's deferred depth decompress drop the bound targets' serial and mark
  its texture used, as the other decompresses do (a later bind of the same targets could be skipped).
- Port 130 (sasrt-nx's R2) keeps a resolve destination's depth words probe when a dynamic-resolution step makes
  it again, so words nothing reads stay unwritten.
- Port 131 (sasrt-nx's) adds two resolve diagnostics, off by default (`sasrt_gpu_diag_depth_words`,
  `sasrt_gpu_diag_resolve_split`), and times the exclusive pairs in the profile header.
- Port 132 adds `tools/ult_port_sync.py` (sasrt-nx's), which takes the base's later ports into a game's port
  (docs/building.md section 7), and sasrt-nx's notes on what base ports cost it.
- Port 133 turns CG-13 (`BLUR_FPCR_ONE_MODE`) on in the Switch build at the user's word, and adds
  `tools/cg13_census.ps1`, the PC check of each game, to the porting prompt.
- Port 134 (from blur-nx) is the XMA frame cache v2: pair-keyed with clock eviction, one frame of catch-up,
  and the codec opened only for a sound that needs it.
- Port 135 (from blur-nx) adds the paired audio pump (off), the speaker config and channel census keys, and the
  stereo frame gain.
- Port 136 (from blur-nx) adds the any-mode float loads' second pass (vector forms under CG-13), the fused
  known-single forms, prefetch rules for the copies and the hand natives' lighter card marks.
- Port 137 (from blur-nx) makes the texture-extent memo two ways a set and names the devices that draw.
- Port 138 (from blur-nx) narrows the Begin*Vertices captures to the constants their shaders read, keeps the
  deferred chain ordered across devices, and queues resolves and clears with only their own state.
- Port 139 (from blur-nx) takes handle lookups off the global lock, starts the timestamp timer only for a game
  that imports it, and adds the direct stereo path and finer XMA and profiler counters.
- Port 140 (from blur-nx) adds the near-exact switches (off) with their censuses, store cards by the copies'
  rule, and leaves out FPSCR writes that change nothing.
- Port 141 (from blur-nx) makes the guard take a NaN that differs only in its sign as the same.
- Port 142 removes `kernel_timestamp_timer_on_import` (port 139's M-38) at the user's word: the timestamp
  timer runs from start-up again in every game.
- Port 143 (from tw2de_nx) drops Xenia's 100 ms wait on saves and dialogs (with the event reset it needs) and
  throttles XMP polling; whole 64-bit arguments, the disc swap's event and the scatter read are off.
- Port 144 (from tw2de_nx) yields at the Xenon's spin hints and unpacks NORMSHORT2 with NEON; its exact FPU and
  VMX forms, the 360's estimate tables, exact_fp and the missing instructions are off by default.
- Port 145 (from tw2de_nx) redeems quiet vertex streams, keeps unused render targets, uploads only the written
  rows of dynamic textures, uses the GPU's 16-bit formats and presents from a helper thread.
- Port 146 (from tw2de_nx) releases mutants without their mutex when nobody waits and reads files in 4 MB
  pieces, host buffers directly.
- Port 147 (from tw2de_nx) adds the PowerPC instruction test NRO (Xenia's hardware-recorded tests) and the
  console's time zone (off).
- Port 148 (from blur-nx) takes Renut's recorded binds, its per-draw lookups and its record lock off the
  frame jobs' path, scans only the changed chunks for set words and adds the Renut audit's CPU batch
  (Blur's console: +3.5, +0.5 and +0.4 fps).
- Port 149 (from blur-nx) never leaves a sample-grid resolve in the view's image (the colour hand-over).
- Port 150 (from blur-nx) caches each indirect call site's target, loads doubles in the vector unit, drops the
  barriers of counted loops and gives the guest compare-and-swap and fences the PowerPC's orderings
  (acquire in a game with isync); the ABI-trust copies are off.
- Port 151 (from blur-nx) gives small C++ allocations per-thread free lists on the Switch (32 MB arena).
- Port 152 (from blur-nx) skips the APC lock on an empty queue and adds the startup-notification option,
  Sphaira's forwarder ids, the guard's keep list and the audio pump's frames (off).
- Port 153 (from blur-nx) lists the blocked guest waits in the stall watchdog's dumps and adds the profiler's
  interval, call-count switch and audout counters, and deko3d's crash breadcrumbs.
- Port 154 (from blur-nx) adds its census, signature, crash-report and RenderDoc tools, and corrects ports
  125 and 145.
- Port 155 (from blur-nx) scales a target's colour by its exponent bias as well as its alpha, and keeps a
  sample-grid resolve from being skipped as unchanged (Blur's menu backdrop). Take it with a shader package
  made again (tools/switch_shaders.ps1).
- Port 156 (from blur-nx) counts the game frames at Swap, so the captures' video works in a game that
  swaps without Present.
- Port 157 (from blur-nx) sends a GPU submission that nvservices refuses again in halves instead of
  aborting (Blur's map-load crashes, a Timeout on a full GPFIFO ring).
- Port 158 (from fnxf_xiii) builds the function registration file at -O0 in the Switch build (1,171 s of a full build down to 37 s).
- Port 159 (from fnxf_xiii) adds kernel and SDK fixes from fnxf_xiii, off by default (timer due times, profile settings, HOME close,
  PC keystrokes), and cleans SaltySD's page.
- Port 160 (from fnxf_xiii) makes the store cards evaluate their address once (less code, fewer loads).
- Port 161 (from fnxf_xiii) holds back barriers between buffer copies, runs the frame bookkeeping after the present, writes deko3d's
  log on its own thread and fixes the surface memo (the EDRAM base).
- Port 162 (from fnxf_xiii) speeds up uam's compiles and frees what each compile leaked.
- Port 163 (from fnxf_xiii) adds uam's register pressure passes, off by default (banjo_deko3d_uam_pressure).
- Port 164 (from fnxf_xiii) sends a frame to the GPU in pieces sized by the frame before, and takes scratch memory out of two host shaders.
- Port 165 (from fnxf_xiii) adds banjo_deko3d_swap_interval (1-4 refreshes an image).
- Port 166 (from fnxf_xiii) adds the MSAA sample mask and absolute wait timeouts, off by default.
- Port 167 (from fnxf_xiii) adds guest callers to the stall dumps, a GPU fault report and better gap tools (find_gaps.py,
  runtime_gap_resolver.py, code_pointer_scan.py).
- Port 168 (from fnxf_xiii) keeps a replaced texture a while for its content's return (no upload again).
- Port 169 (from fnxf_xiii) adds the scaler's source crop at present, off by default.
- Port 170 (from fnxf_xiii) lets a D3D fence wait for pending memexport results, off by default.
- Port 171 (from fnxf_xiii) untiles large texture levels on two helper threads with the render thread.
- Port 172 (from fnxf_xiii) lets the guest's vblanks follow the display's refreshes, off by default.
- Port 173 (from rehatched-nx) adds hook bodies for later XDKs (GetDeclaration, Bind and gamma with Flags), not bound.
- Port 174 (from rehatched-nx) can keep every bound surface's header as bound (banjo_renut_all_surface_headers, off).
- Port 175 (from rehatched-nx) translates a shader export to a register with no name as a plain register write.
- Port 176 (from rehatched-nx) lets input_script split at ';' and spaces, and adds the XDK 2.0.9407 notes.
- Port 177 (from blur-nx) adds Blur's Renut host batch (render thread ~16 % faster per draw on its console),
  1 % lows in the 10 s report, the image heap's spare chunk, the UI-upscale band fix and the game menu.
- Port 178 (from blur-nx) wires the game menu into the base's app (A+B+X+Y+L+R opens it, + closes it).
- Port 179 (from fnxf_xiii) adds the EDRAM carry, off by default (banjo_renut_edram_carry): a colour target drawn
  without a clear in a frame starts from the picture last written over its EDRAM base.
- Port 180 adds menu_background_opacity: the game menu's black background in percent, a row under Menu colour and
  Menu font.
- Port 181 turns port 168's texture park off by default: on Blur's console it drew whole races with ghosting,
  colour fringes and grain.
- Port 181 corrected (Blur, the same day): the texture park did not break Blur's picture (that was slow
  instrumented builds); it stays off because it took back no texture in Blur or Katamari.
- Port 182 (from blur-nx) sends the game menu's combo once a press across pads (Ryujinx with three pads opened
  and closed the menu at once).
- Port 183 (from blur-nx): with logging off, stderr stays in memory (a crash report carries it) and nothing is
  written in logs/; with logging on, rex_stderr.log appears at its first write.
- Port 184 (from blur-nx): the forms self-check expects what the near-exact switches choose (#1, #17).
- Port 185 (from blur-nx): tools/run_pc.ps1 -Game and tools/switch_remote.py mv (refuses to replace a file).
- Port 186 (sasrt-nx's sync): the post-codegen passes find the generated files by the port's project name
  (<project>_recomp.N.cpp, _pch.h, _init.cpp), not renut_ only; near_exact.py stopped and fp_env_files.py missed
  the FPSCR writers in a port with another name.
- Port 187 (sasrt-nx's sync): port 144's builders in rex::codegen::extra_insn, so a port's own build_ldbrx (and
  the rest) still links.
- Port 188 (sasrt-nx's sync): A/B targets 256-511 are a port's own; the base's stay 1-255.
- Port 189 (from sasrt-nx): the game menu leaves out a settings row whose key the build does not define (a port
  without Katamari's frame_cap needs no edit there).
- Port 190 (from sa2-nx): FFmpeg's nine configure-made files (config.h, avconfig.h, ffversion.h, six lists) are
  in the tree; FFmpeg's .gitignore had kept them out, so a fresh clone could not build.
- Port 191 (from S4ep1-nx, with culdcept-nx): tools/built_ptr_scan.py lists code addresses built in code that no
  translated function starts at (Sonic 4's Mad Gear crash); pointer_fixpoint.py reads ori's source right.
- Port 192 (from TFU-nx via S4ep1-nx): a semaphore's release wakes one blocked thread per count, not all.
- Port 193 (from TFU-nx via S4ep1-nx): a toml that does not parse is reported; logs and crash reports start with
  the build's stamp; the last launch's logs are kept; the guest crash report on the PC too.
- Port 194 (from TFU-nx via S4ep1-nx): build fixes, a shader the translator cannot take left out, the shader
  cache's blobs by #embed.
- Port 195 (from S4ep1-nx): input_stick_deadzone (off); the game's message boxes at twice the size.
- Port 196 (from TFU-nx and S4ep1-nx): Renut takes XDK 2.0.6534's and 2.0.11626's device snapshots, render
  heights from 360, the FPS overlay counts the images shown, GetFunction hook bodies (not bound).
- Port 197: tools\build_pc.bat runs code generation and post_codegen first on a fresh clone.
- Port 198 (from deadpool-nx): XMA freeze fixes (a frame split across packets, a decode loop that writes nothing,
  a disable during a worker's decode).
- Port 199 (from deadpool-nx): stack forwarding ends at every branch and call.
- Port 200 (from deadpool-nx): inline_memcalls.py takes several memcpy / memset addresses.
- Port 201 (from deadpool-nx): the guest spinlock helpers leave another thread's IRQL alone.
- Port 202: sasrt_renut_depth_restore off by default (it drew Sonic 4's title sky white); sasrt-nx sets it.
- Port 203 (from sims3-nx): saves on Horizon: delete on close, an open file replaced, one Horizon file per path.
- Port 204 (from sims3-nx): raw device paths canonical; a module's title-update patch from update:.
- Port 205 (from sims3-nx): a title's relaunch of itself loads the NRO again with its launch data.
- Port 206 (from sims3-nx): the L+R+trigger shortcuts fire on release, and not with both triggers.
- Port 207 (from culdcept-nx): Shader containers of version 0x10.
- Port 208 (from culdcept-nx): banjo_renderdoc_game_s ticks from the Swap hook.
- Port 209 (from culdcept-nx): RENUT_ALPHA_TEST_UNORM8.
- Port 210 (from culdcept-nx): headless_keyboard_text.
- Port 211 (from culdcept-nx): Renut's GPU callbacks.
- Port 212 (from culdcept-nx): thread_suspend_log.
- Port 213 (from culdcept-nx): The device's own vertex declaration.
- Port 214 (from culdcept-nx): banjo_renut_diag_fast_force.
- Port 215 (from culdcept-nx): A cancelled keyboard.
- Port 216 (from culdcept-nx): Switch.
- Port 217 (from culdcept-nx): XamInputGetState clears the state of a controller that is not connected, as the console does.
- Port 218 (from culdcept-nx): Read-only game files keep their host handle after the guest closes them.
- Port 218, its follow-up (from culdcept-nx): an open that fails while game-file handles are parked closes them all and is tried again.
- Port 219 (from culdcept-nx): With the indirect census on, an indirect call outside the image is logged with its guest function and call site, before the "unregistered function" stop that names only the target.
- Port 220 (from culdcept-nx): A controller that connects after the game showed its sign-in screen is signed in as a guest.
- Port 221 (from culdcept-nx): input_script_p2 / _p3 / _p4.
- Port 222 (from culdcept-nx): The draw log.
- Port 223 (from banjo-nx): port 87's tiles-once check reads this XDK's device offsets.
- Port 224 (from banjo-nx): post-codegen tools: indirect sites keyed by their own function, the r1 / lr proofs with the base's own helpers.
- Port 225 (from banjo-nx): run_pc.ps1 quotes paths with spaces; six diagnosis tools.
- Port 226 (from banjo-nx): the forms self-check knows REX_NX_FCTI_NO_NAN; banjo_hot_bulk_lines.
- Port 227 (from banjo-nx): a game may change its Settings rows in the game menu.
- Port 228 (from banjo-nx): deko3d unpacks a shader's GLSL when it needs it instead of keeping it (the console's out-of-memory crash after level loads).
- Port 229 (from banjo-nx): pipelines a draw asked for are built before the list's.
- Port 230 (from banjo-nx): the Switch writes rex_profile.log only with logging on.
- Port 231 (from banjo-nx): BANJO_GENERATED_NO_TRAPPING_MATH keeps -ftrapping-math on the files that set the rounding mode (the switch stays off).
- Port 232 (from banjo-nx): the DKSH cache tool's --round-guess; banjo_deko3d_log_misses.
- Port 233 (from banjo-nx): the stage census's off check costs a load, not a call.
- Port 234 (from banjo-nx): the shader compiler's share of its core counts every compile.
- Port 234, its follow-up (from banjo-nx): a draw's shader compile never waits behind the compile rest.
- Port 235 (from banjo-nx): profile_per_draw.py, ab_halves.py, deko3d_miss_coverage.py --nearest.
- Port 236 (from banjo-nx): the renderer's diagnostic censuses compiled out of the Switch build (BANJO_SWITCH_DIAG_CENSUS, off).
- Port 237 (from banjo-nx): the GPU round's On() is one byte load.
- Port 238 (from banjo-nx): one copy each of FillTextures, PushFloatConstants and Replay; train PGO again after ports 236-238.
- Port 239 (from banjo-nx): BANJO_SWITCH_RENUT_DEBUG_INFO (-g for the renderer and plume, the same code) and tools/profile_inline.py.
- Port 240 (from banjo-nx): the NaN flush key read once a constant upload, not once a group.
- Port 241 (from banjo-nx): an urgent shader compile (a fetch-specialised pipeline) takes no compile rest.
- Port 242 (from banjo-nx): -fno-threadsafe-statics on the switches' files the draw path calls (ultimate.cpp, banjo_renut_tuning.cpp, render_thread.cpp); AbTargets under std::call_once.
- Port 243 (from banjo-nx): the A/B word as a plain int for the draw path (g_ab_off_plain); Latch() tests a flag on its own line.
- Port 244 (from banjo-nx): the 10 s report's per-draw counts off with log_level "off" or banjo_renut_draw_counts = false (the A/B's draw count kept).
- Port 245 (from banjo-nx): the GPU round's On() answers as plain bytes.
- Port 246 (from banjo-nx): FillTextures' skips: an unasked call's compare and copy, a slot answer's epoch buckets (A/B 170).
- Port 247 (from banjo-nx): PrefetchShaderBehind skipped for a stage whose shader is the last op's (A/B 171).
- Port 248 (from banjo-nx): TextureFetch::FromGuest in NEON.
- Port 249 (from banjo-nx): banjo_renut_ring_spin_us, an experiment (0, off).
- Port 250 turns port 161's banjo_deko3d_copy_run_barriers off by default: on Blur's console it drew rainbow colour
  fringes in races, its release NRO too (the ghosting port 181 blamed on the texture park).
- Port 251 (from banjo-nx): the deko3d command stage on the system core (4-core mode; the render thread records, a
  thread on core 3 plays into deko3d), the cache-warming helper and render-thread cycles 1-4: in N&B on the console the
  render thread -14.9 % a draw, fps +6.4 %. Kick submits off and the SMAA hand-over on, on the Switch.
- Port 252: four cores for Katamari again (its forwarder 0100080021954000 in its tomls), so port 251's stage has core 3.
- Port 253 (from rr6-nx): tools/deko3d_variant_cache.py --generic also writes each pipeline's own generic variant
  (926, 950-973 and 977 stay in it), which the prebuild otherwise compiled blocking: RR6's 10 % GPU gap after the sync.
- Port 254: the uam compile thread on core 2 by default (banjo_system_core_uam off); port 251's stage and warm helper
  keep core 3, where a race compile took minutes under them.
- Port 255: dynamic resolution with a switch for each mode (handheld off, docked on at 972-1080 by default),
  the game menu's fixed and dynamic resolution rows for each.
- Port 256 (from sasrt-nx): sasrt_compile_threads_core (2): every shader compile thread on core 2 (-1 floating, -2 the
  old keys).
- Port 257 (from sasrt-nx): sasrt_resolve_remake_carry: a resolve destination remade at a dynamic resolution step keeps
  its content; sasrt_resolve_alias_previous, off.
- Port 258 (from sasrt-nx): weak stand-ins for the FPS overlay's counter and RenderDoc's game frame tick, so ports
  without those files build display_sync.cpp and frame_stats.cpp.
- Port 259 (from sasrt-nx, rr6-nx, culdcept-nx): the smaller game files in the SDK: .lz4b version 2 (ZXC), NAME.hevc
  (H.265 movies), NAME.opcm (PCM as Opus), NAME.xmo / NAME.xmop (XMA as Opus), the merged lookup, libopus (rexopus) and
  tools/switch/nxvideo as the static library renut_nxvideo.
- Port 260 (from sasrt-nx): its render-thread rounds 2-4's 13 universal items (A/B 190-203, groups 241-243), on.
- Port 261 (from sasrt-nx): sasrt_resolve_alias_previous (off) no longer takes a read of the latest depth resolve's
  words (stripes through SASRT's far scenery below 1x).
- Port 262 (from the Cave ports): the handheld GPU boost (RexSwitchApmApply) changes nothing when the clocks read 0
  (Ryujinx: the SDK overlays drawn after it stayed invisible).
- Port 263: sasrt_gpu_seed_cpu_direct off by default (banjo-nx's vertex explosions with it on).
- Port 264 (culdcept-nx's two-size VFS index, for every kind): the index keeps a stand-in's SD size, so a game
  folder with .lz4b / .hevc / .opcm / .xmo / .xmop files is no longer scanned again at every start.
- Port 265 (rr6-nx's): downloadable content read in place from its packages, no longer unpacked at the first start.
- Port 266: a VFS index made by the web installer is taken from a renamed folder and always validated, so the first
  start skips the full scan.
- Port 267 (Katamari): the movies by FFmpeg's WMV3 decoder, or by NVDEC once the installer re-encoded them to H.265.
- Port 268: predicated tiling: a draw predicated to one tile keeps its screen viewport (Katamari's collection
  screen, columns 2 and 4).
- Port 269 (the Peggle 2 session's finding): the app's dialogs are released in OnShutdown, before the SDK frees
  their drawer (a normal quit faulted in ~GameMenuDialog).
- Port 270 (sasrt-nx 1.0.1, blur-nx's): newlib's break moves under malloc's lock, and the GPU region's free bottom
  goes back before a move fails (in place: no malloc inside newlib's extend).
- Port 271 (sasrt-nx 1.0.1): the memory governor watches the CPU side's own room (heap and the region's free
  bottom), and the GPU region leaves the CPU side a reserve (sasrt_region_cpu_reserve_mb, 160).
- Port 272 (sasrt-nx 1.0.1): sasrt_dynamic_docked_start_top, off: docked dynamic resolution may start at its top.
- Port 273 (sasrt-nx 1.0.1): a bad_alloc crash reason gets the heap's figures.
- Port 274 (banjo-nx's): the DKSH cache's index file: the start reads the records from it instead of walking the cache.
- Port 275 (banjo-nx's): a draw repeated for the next predicated tile is drawn once over both tiles (tiles one above
  the other; pass twinsel for a listed shader whose twins differ in one register).
- Port 276 (banjo-nx's): a 60 cap never holds a frame past its time to rejoin the refresh grid.
- Port 277 (banjo-nx's): deko3d_variant_cache --runtime-log alone, switch_remote.py append. Its EndTiling
  resolve-once is not taken (the base's EndTiling is Katamari's form).
- Port 278 (vivapinata-nx's): an XMA sound at 22,050 Hz is taken from 24 kHz Opus.
- Port 279 (sa2-nx's): the colour and depth hand-over draw a target's other destinations before the last one takes
  its image (a target resolved into two textures lost one: SA2's shadows).
- Port 280 (vivapinata-nx's): port 275's tile-twin compare takes the device snapshot's end and m_Constants from d3d.h.
- Port 281 (banjo-nx's): a resolve left in the UI target's image is settled before the UI scale pass writes the
  target (N&B's front buffer lost one a frame).
- Port 282 (blur-nx's): a refused GPU pin or mapping is tried again for up to 10 s, and deko3d's aborts write
  rex_crash.log; the nv failure-injection and stress tests (off).
- Port 283 (blur-nx's): audout's refused buffers are appended again instead of lost.
- Port 284 (ilomilo-nx's): the host geometry shaders write no clip distance where the vertex shader writes none
  (Ryujinx clipped rectangle lists on an undefined value: wedges; the console was unaffected).
- Port 285 (ilomilo-nx's): the tile-twin merge's literal check reads the active shader table.
- Port 286 (ilomilo-nx's): Katamari's SetGammaRamp / SetPWLGamma take Flags; port 173's Flags hooks bound.
- Port 287 (ilomilo-nx's): the lock hooks' later-XDK forms with the unused second argument (not bound here).
- Port 288 (ilomilo-nx's): `ilomilo_physical_census`, live D3D physical allocations by size and caller (off).
- Port 289 (ilomilo-nx's): PA_CL_CLIP_CNTL's clip_disable and rectangle-list depth clamping, as keys (off).
- Port 290 (ilomilo-nx's): the Switch's player numbers (on), sign-in on connect and local profiles for players 2-4
  (off), a player's own gamer picture (ilomilo's two-player leak).
- Port 291 (ilomilo-nx's): its tools (hook bypass check, the Ryujinx rexglue logs, RenderDoc geometry-stage tools and
  more); the copy tool leaves out a bulk entry a source names.
- Ports 292-311 (asura-nx's, hardened: every behaviour change keyed): SDK safety fixes (UTF-8 never throws, bounded
  content names, XamContentCreate's root name), Switch input and paths, XMA inline mode 3, guest thread layout options,
  EDRAM 32bpp view sync and alias clears, the stacked resolve alias, spec words only for written targets, the fixed16
  bias clamp, hardware sRGB, null textures, depth dirty rectangles, BeginIndexedVertices, POSITION5-7 (opt-in),
  LOG/RSQ of |x|, newer fetch forms, deko3d vertex state, tools, sampler descriptors, hitch windows and the pacing
  panel. Picture changes are off by default.
- Ports 312-318 (deadpool-nx's, hardened): NtOpenFile's ShareAccess, the read position, the overlapped result last,
  ListFiles, the content manager's I/O, DLC keys, a frame diagnostic, a system-core duty cap, render-thread speed-ups
  (on, keyed), sparse streams and drop unused depth (off), small items.
- Hardening of ports 284-291 and two base gaps found by the audits: the fast path's render-state words include
  clip_disable (port 289's key) and its number keys on the targets' gamma and bias bits.
- Port 319 (deadpool-nx's, found by the audit): TryCustomOverride, a port's hand-written native ahead of a copy.
- Ports 320-328 (S4ep2-XBLA-nx 0.5.1's, hardened): diagnostics, 32_FLOAT view pairs and 7e3 resolves (off), the
  waterfall GLSL pass (opt-in), frame captures (off), shader variants prepared before the game (off), build order, merged
  vertex inputs (off), XDK tools.
- Ports 329-331 (blur-nx 1.0.2's save-crash fixes, GitHub issue #9, hardened): the XMA frame cache under the memory
  governor, atomic saves (a save written again set aside until the new one closes, put back after a crash mid-write), a
  bounce buffer that falls back instead of throwing, the APM hint without Mass Effect's key.
- Port 332 (blur-nx's): content_backup_root's copies one folder per profile.
- Port 333 (blur-nx's advice): content_backup_root copies saved games only, not DLC folders.
- Ports 334-357 (dmc_devil-nx v1.0.0's, hardened): static modules and their store cards, flags and title-update path,
  Katamari's pack hiding only in Katamari, UTF-8 NRO names, port 315's recorded index count fixed, device offsets in one
  place, exact hand-over and resolve savings (all-KEEP stencil, masked colour targets, one-target float resolves, blend
  words), shader tool speed-ups; picture changes off (wide alpha, vector kill lanes, sRGB RGBA8, write-order view sync,
  full-screen take, uam flags, the PWL fit, CRT cards after the write).
- Ports 358-369 (pokersmash-nx 1.0.0's, hardened): profile settings saved without a throw, under a lock, within the
  console's size; the main thread on processor 0 and a gamer picture from a Switch user's icon or a file (both off, a
  game's toml turns them on); a PC crash report's host stack scan (off); the hot copies' shard count in one line;
  diagnostics and tools.
- Port 370: tools/state_block_scan.py, whether a game uses Direct3D state blocks (Poker Smash: its two; Katamari: none).
- Port 371: per-XDK signature tables of Renut's hooks (XDK 2.0.5632 from Katamari, 2.0.6534 from Poker Smash), the `struct` mask and the `hooks` command of tools/xdk_sigmatch.py.
- Ports 372-384 (ssasr-nx's sync up to fe59765a, hardened and audited): the guest block hook and guest critical
  sections for title hooks, data on 2 MB blocks (off), threads by start address, the host50 batch (exact, on),
  the submit worker, setter log and draw runs (off), loads batches A/B (the ring kept at 16,384), urgent GPU
  rounds, depth slices (off) and cleared resolves, register passing in the copies, the non-exact switches and
  censuses (off), XenosRecomp's do-while loops, build and tool fixes.
- Port 385 (ssasr-nx's 7c0cd28b and bcf8edc0): the capture pool's churn (rounded growth, a 64 MB cap by default,
  ssasr_capture_pool_mb), the hooks' fast-path counters relaxed, SsFilter's anisotropy lookup only when needed.
- Port 386: the porting prompt's not-exact censuses (step 7) and media step (step 8); the loose barriers' keep list per port.
- Port 387: the data and bss on 2 MB blocks on by default (`ssasr_code_blocks_data`; `= false` in the player's toml
  keeps them on 4 KB pages; with no heap for the copy, the code alone); the rebasing prompt's not-exact censuses and
  media step.
- Port 388 (ssasr-nx's 941eac99, N18): named state tags can stand for a port's own chunk sets (`ssasr_tags_narrow`, off;
  `ssasr_tags_narrow_map`, empty), with a census for the candidates and a helper for the port's hooks. No gain on
  ssasr-nx's console; Beautiful Katamari's staged draws carry no state tag.
- Port 389: the porting and rebasing prompts take ssasr-nx's console results (the submit worker the one win, the setter
  log a loss, draw runs and N18 nothing) and a rule: less work on the PC is a candidate until the console's A/B.
- Port 390: asura-nx's clamped generic pipelines off by default (`asura_renut_generic_keeps_clamps`): a draw waited for
  their compile, stalling the render thread up to half a second in a Gears of War port.
- Port 391: a guard that checks the float constants are where d3d.h says (`renut_delta_layout_guard`, every 256th
  capture, retiring after 1024 clean looks; 0 turns it off): a game whose constants lie elsewhere gets an error line
  and the newer delta paths off instead of a grey picture. Both prompts check the device layout first.
- Port 392: the porting prompt's first census run also takes the relaxed-float, delta-chunk, call-verify, indirect-call
  and audio-channel censuses; step 7 decides from its numbers.
- Port 393: the rebasing prompt's first census run takes the other censuses too; the indirect call census a file a
  scene in both prompts.
- Port 394 (ssasr-nx's 1.0.0 commits): triangle lists past their vertex fetch range cut as the 360 leaves them (hardened
  to a dead suffix), small resolves the CPU reads written back to guest memory, a brightness option, a configure-time
  toml check; the post chain's ping-pong and N60/N61 off.
- Port 395 (Gears-NX): real occlusion queries (off, with a port's Issue hook), a faster start (the GPU profile on a
  thread, the pipeline list in one read, the XEX's crypto on the CPU's instructions), ReverseNX-RT's saved mode, the UI
  target kept, PC Vulkan uploads, threads placed by entry point, SDK hooks for ports.
- Port 396 (Fable 2 NX's SDK fixes): a null IO completion wait, reference leaks, TOML strings and saved keys in the
  settings file, DbgBreakPoint as on a retail console, a real crash instead of a hang, the Renut-off fallback's
  registers, the emulated GPU's ring, setjmp / longjmp in the dead-store pass; allocation failure lines.
- Port 397 (Fable 2 NX's renderer): upload-chunk guards against GPU faults, fewer export shader compiles, the
  _AS_16_16_16_16 twins, DXT3A sizes, more scratch, known-taken jumps off the state machine, the deko3d image pool,
  lock-driven textures checked at every bind.
- Port 398 (tekken6-nx): a codegen miscompile in loop_locals.py, SignalObjectAndWait's Alertable from the right
  register, the message box with the controller.
- Port 399 (sleeping-dogs-nx 1.0.3): a NaN-safe stereo fold, preferred cores, a thread-name race, the guest backtrace
  in crash reports, mismatched title updates rejected.
- Port 400 (sleeping-dogs-nx's kernel waits): its whole threading file as a build-time alternative (CMake
  REX_THREADING_HORIZON_WAITS, off); the address wait's signal stores ordered.
- Port 401 (sleeping-dogs-nx): handle lookups without the table's lock, in reader stripes (off), the writer's wait
  bounded.
- Port 402 (sleeping-dogs-nx): guest critical sections on Horizon's address wait (off); its spin-count cap left out.
- Port 403 (tekken6-nx): the fast mutant acquire, one compare-and-swap for a free or own mutant (off), with its test.
- Port 404 (tekken6-nx): PulseEvent and SignalObjectAndWait as the 360 does them, and strict grants on the address
  wait (off), with their test.
- Port 405: the census of ports 400-404 in the porting and rebasing prompts' census run (a threading census line,
  the Switch profiler's late releases); each key turned on for a game when its census is fine.
- Port 406 (Fable 2 NX): a vertex fetch at a small negative index reads the guest memory before its buffer, as the
  console does (its particle trails' "laser beams").
- Port 407 (Fable 2 NX): a tiled texture a CPU lock wrote is hashed whole at its next check (a video frame the
  sampled hash missed).
- Port 408 (Fable 2 NX): a memory export writes back only the words the GPU changed from its seed (CPU writes in the
  range kept: its heap corruption).
- Port 409 (itc-nx): XenosRecomp splices a loop's outlined cold branch back in, so such shaders leave the switch(pc)
  state machine (Import Tuner Challenge: 198 pixel shaders, 0-2 fps scenes on the console fixed).
- Port 410 (itc-nx): the rectangle list geometry shader's position parameter; the shader dump takes XDK 2.0.3215's
  containers.
- Port 411 (itc-nx): the renderer's latched switches and hot draw helpers inline; two build fixes for its options.
- Port 412 (tekken6-nx): post_codegen takes the executable the manifest names (ro_constants kept the import records'
  loads as loads for a game folder outside the repository).
- Port 413 (tekken6-nx): D3D12 pipelines take their stencil reference (every stencil draw on the PC used 0).
- Port 414: guest memory queries one page past a heap's end no longer read past the page table.
- Port 415 (Fable 2 NX): vertex declarations show the guest the original object's count and elements.
- Ports 416-419, the shader round (exact or closer to the 360, on by default; the user, 2026-11-30): gears-nx's float
  literals (no fp64 in the gamma fetches; bit-identical), sleeping-dogs-nx's Xenos LOD rules (computed plus register LOD
  plus bias) and two-component swizzle (RGGG), and nine fetch-type slots for banjo_gpu_fetch_spec (pipeline list
  version 8). Katamari's shaders are unchanged by them.
- Port 420 (Theft4-NX): the XAudio mix native takes vmaddfp as the generated code does (fused on the Switch).
- Port 421 (Theft4-NX): a refused allocation in the XMA frame cache leaves the frame uncached instead of ending the game.
- Port 422 (Theft4-NX): the spin-lock exports' raw bodies take the caller's PCR directly (no context check a call).
- Port 423 (Theft4-NX): an SDK shortcut inside input_menu_combo no longer fires with the game menu.
- Port 424 (Theft4-NX): an app hook as each guest thread starts (RexAppGuestThreadStarting; empty by default).
- Port 425 (Theft4-NX): the stack-forward and call-reload checks log each mismatching site once.
- Port 426 (Theft4-NX): Zcull is dropped after the EDRAM depth restore (deko3d), through the command stage.
- Port 427 (Theft4-NX): D3D12's command fence waits by value (a fence signalled twice could hang the PC's present).
- Port 428 (Theft4-NX): the depth restore's half-tile swap in guest pixels, at any render scale.
- Port 429 (Theft4-NX): the render-state number's hash covers sig[7]; a new RB_COLOR_INFO raises the surface epoch.
- Port 430 (Theft4-NX): the debug overlay's frame statistics are fed.
- Port 431 (Theft4-NX): the renderer's host threads are named on the Switch (the CPU profiler, the named thread tables).
- Port 432 (Theft4-NX): the 10 s report's draw counts are kept only where its lines are logged.
- Port 433 (Theft4-NX): the deko3d barrier options are logged at start.
- Port 434 (Theft4-NX): banjo_renut_fast_draw_verify says where the keys differ.
- Port 435 (Theft4-NX): SetFence's two device offsets are named in d3d_native.h.
- Port 436 (Theft4-NX): the overlay counts its presents; the game menu logs that it is drawn and presented.
- Port 437 (Theft4-NX): the draw log shows the stencil words and the pipeline key's hash.
- Port 438 (Theft4-NX): the copies' lvlx / lvrx / vor triples as one 16-byte load (THEFT4_HOT_MERGED_LOADS ON).
- Port 439 (Theft4-NX): the guard makes a prefix difference again before counting it.
- Port 440 (Theft4-NX): renut_stage_core3_fallback puts the command stage on core 3 without a system core (off).
- Port 441 (Theft4-NX): the record heap, ring sink and vertices scratch sizes are keys (the base's sizes by default).
- Port 442 (Theft4-NX): renut_restore_stencil restores the stencil with the EDRAM depth (off: eight passes a restore).
- Port 443 (Theft4-NX): banjo_renut_diag_show_texture takes a list shown in turn.
- Port 444 (Theft4-NX): renut_diag_ps_constants logs one pixel shader's constants and texture slots.
- Port 445: a draw whose nine-slot pipeline builds takes its four-slot one when built (port 419's cost).
- Port 446: port 408's export snapshot made once, its write-back by runs (the same words).
- Port 447: port 407's lock check no longer uploads a texture whose bytes are unchanged (two uploads a lock before).
- Port 448: port 394's verdict kept while the store cards prove the index list unwritten.
- Port 449: port 429's epoch raised only for format or exponent bias changes, and counted.
- Port 450: port 419's kept spec answers compare bound fetches 4-8 too (a draw could keep stale fetch types).
- Port 451: port 397's image pool reuses and trims with nothing else retired; no lock while none is ready.
- Port 452: port 397's lock-free records registered and dropped without the map's lock.
- Port 453: port 397's upload-ring guard cleaned once, not every frame.
- Port 454: port 394's clear-colour tokens made only with ssasr_handover_pingpong.
- Port 455: hot-path keys of ports 422 and 441 latched without a guarded static; port 395's thread line limited.
- Port 456: port 401's costs while off removed; port 403's thread key without a TLS guard.
- Port 457: port 399's NaN-safe stereo folds four samples at a time on NEON (bit-identical).
- Port 458: memo key fixes from an audit (a re-pointed surface header, held fetch slots, fetch filters, a kept smaller
  depth, options changed at run time, plume's bound state hash).
- Port 459: 44 hot-path keys latched without a thread-safe-static guard; critical-section settings in one word; the
  unlock scan only for textures; perf counter adds off when no report is written.
- Port 460: the porting and rebasing prompts check what ports 413-459 added (the merged loads' check run, the new
  count lines, the stencil restore and stage fallback decisions).
- Port 461: ssasr-nx's shader-cost batch 1 (A/B 306-316, on): fetch constants 8-15's conversion words, every fetch's
  resolution scale code, the texel step's size round trip where the scale is 1, the pixel origin (0, 0), and a vertex
  shader's bound fetches (index, layout, byte order, types 4-15, the host index offset 0) as constants of the draw;
  port 419's fetch types 4-8 and ssasr-nx's 4-15 in one key field; pipeline list version 9; the shader census tools.
- Port 462: ssasr-nx's shader-cost batch 2: a colour resolve copies only what changed since the same resolve
  (ssasr_resolve_dirty_rect, A/B 317, on); the frame's last resolve into a shorter front buffer is scanned out from the
  target's rows (ssasr_scanout_rows_handover, A/B 318, on); the UI depth target filled in parts (ssasr_ui_depth_partial,
  A/B 319, off); diagnostics (off) and the GPU profile by A/B half.
- Port 463: XMASetLoopData reads the caller's 12-byte loop data, not a whole context (rr6-nx; its looping music got a
  loop count of 0); only the loop fields written, one atomic word at a time.
- Port 464: the code generator's vpkd3d128 types 3-5 with the destination the source register read a copy (a negative
  first element came out positive; Beautiful Katamari has four such sites).
- Port 465: a clear with a depth target smaller than its colour target made one target at a time (Vulkan lost the
  device).
- Port 466: the colour hand-over and the drawn resolves hardened, keys on (Sonic 4 Episode II's pause garbage): a
  target that loses a left-in-the-image resolve has its later ones drawn (renut_handover_quarantine), a new
  destination's first resolve is drawn (renut_handover_seed_dest), a resolve's rect cut to the source's image.
- Port 467: upstream ReXGlue v0.12's srad / sraw carry for full shifts and fctid / fctidz at 2^63 (codegen options
  shift_carry_exact, fctid_2p63_exact, on).
- Port 468: a stub warns once per site; DbgPrint skips the guest format when its line would not be logged.
- Port 469: guest calls in tail position as guaranteed tail calls (tools/tail_calls.py, the last post-codegen step).
- Port 470: tools/swap_sink_census.py, an analysis-only census of whole-function swap sinking (0.2 % of loads in
  Beautiful Katamari and Ridge Racer 6 beyond what the compiler folds within a block; the pass not built).
- Port 471: the code generator's mtmsrd regions per thread (the process-wide mutex with -DREX_MSR_GLOBAL_LOCK).
- Port 472: audio_client_workers (on): an Audio Worker per audio render client, their guest code still one at a
  time.
- Port 473: renut_dksh_unlocked_reads (on): DKSH cache records read without the cache's lock.
- Port 474: heap_used_bitmap (on): range allocations search a bit per page (the same pages as the scan).
- Port 475: Renut's translator emits acyclic control flow with jumps back as straight-line code, not the switch(pc)
  state machine (RENUT_RECOMP_ACYCLIC_REORDER=0: as before); a census line per state machine shader.
- Port 476: renut_static_linear_textures (on, builds without store cards only): steady linear textures checked by
  their samples, their whole hash every 16th frame.
- Port 477: me_constants_exact_extent (on): the native renderer's float constants up to the last declared
  register when nothing reads one relatively.
- Port 478: ssasr-nx's Sunshine Tour shader items (A/B 330-336: layer counts, -FLT_MAX, texel step sizes and the
  GPU's reciprocals, the preshader), exact, on; their check and census diagnostics off.
- Port 479: ssasr_present_uncompressed (on): swapchain images without hardware compression; the compute scan-out
  (off) and plume's storage images on deko3d.
- Port 480: banjo_renut_smaa_also_after_ps, deko3d_variant_cache.py --code-copy, switch_remote.py rm, console_drive.py
  --tap; ssasr_cascade_layers came along, off.
- Port 481: sleeping-dogs-nx v1.0.4's split exports: an export's vector operands take the lanes the scalar half
  leaves (SD_RECOMP_EXPORT_SPLIT_LANES=0: as before); a census line per changed export.
- Port 482: sd_renut_scale_ratio_keys (on): the sampler and viewport caches keyed on a scale code's ratio
  (dynamic resolution's flickering textures).
- Port 483: port 400's optional threading file without the unlocked Event::Signal / Reset returns.
- Ports 484-504: pgr3-nx's hand-off (Project Gotham Racing 3): FPSCR on host threads, XDK 2099 tools, title
  playlists (WMA v2, MP3, Opus stand-ins), real occlusion answers (off), relaunched titles (off), frame_cap "Game"
  (the new default), uam's register allocator fix, the translator's cube directions in registers and unguarded
  reordered blocks, page hashes for cached ranges, async overlapped reads (off), bound fetch byte order, cube-face
  resolves drawn, analysis tools; hardened (keys, guards, a verify key, tests).
- Ports 505-508: dmc_devil-nx v1.0.1: STFS chains end at a missing hash entry; dmc_upload_ring_reclaim (on): GPU
  memory reclaimed and smaller upload chunks when one cannot be made; gears_fused_fp10_resolve (off, near-exact);
  tools/dmc_ue3_shader_scan.cpp.
- Port 509: ssasr-nx's shader variant predictor (tools/deko3d_variant_predict.py, --predicted, --shipped-only,
  --res-copies; tools/predict_curve.py, tools/res_check.py). Guide: docs/shader-variant-predictor.md.
- Port 510: the compressed (version 2) DKSH cache: the NRO unpacks dictionary-compressed records;
  tools/deko3d_dksh_dict.py, deko3d_variant_cache.py --dksh-dict.
- Port 511: tools/run_pc_verify.ps1 keeps its own keys apart from -Extra (they were the same variable).
- Port 512: frame_cap "Game" reads the presentation interval in D3D_InitializePresentationParameters as well (a
  game with its own device init); docs: a port's own texture size buffer words from entry 96.
- Port 513: `sasrt_export_cpu_wins` (off): a memory export's late write-back is dropped when the CPU changed its
  window since the seed (SASRT's frames-ahead-1 crash).
- Port 514: `sasrt_renut_kick_stream_copies` (off, exact but costly): with frames ahead, the game thread copies the
  dynamic vertex streams at each kick, and the render thread converts from the copies (no exploding meshes).
- Port 515: stream cache memory (on, the same pixels): overlapping whole copies refused, eviction for room at the
  cap, no over-cap whole copies while memory is low, the drain drops drawn, whole and fetch copies too.
- Port 516: a swapchain image without a memory block skips the present instead of crashing.
- Port 517: diagnostics: physical-heap read faults logged with the guest context, provisional pipeline binds,
  `sasrt_diag_fence_callers`.
- Port 518: tools: pass_nofxaa matches FXAA by shape again; gpu_profile_summary.py item names.
- Port 519: SMAA's edge pass with four samples a pixel (`sasrt_gpu_smaa_quad_edges`, on, the same pixels;
  SASRT's edge pass 0.95 to 0.82 ms a frame). Warning: `ddy` / `fwidth` read 0 in host shaders on deko3d (uam).
- Port 520: port 515's overlap share rule only while the stream cache evicts for room
  (`sasrt_whole_overlap_pressure_frames`; Ocean View back to 25 fps); the overlap memo before the page scan; kick
  notes without repeats.
- Port 521: uam keeps both powers of two when it folds a chain of multiplies (lp3-nx's uam patch 9; shaders that
  lost a factor now match their GLSL). The DKSH cache tag is `uam110-sw8-bnx5`: caches are compiled again, and the
  web installer needs its wasm uam and tag updated.
- Port 522: XNetRandom and XeCryptRandom give random bytes (`lp3_guest_random`; UE3 checkpoints kept actors by GUID).
- Port 523: a listener asked for an id it lacks stops being signalled (`lp3_notify_unmatched_reset`; Wwise spun).
- Port 524: the game menu blocks the controllers only while it is drawn (`lp3_menu_input_block_ms`, 500).
- Port 525: DKSH cache records written without the lookups' lock, synced once a second (`lp3_dksh_store_unlocked`).
- Port 526: the XDK's SwitchToFiber as host fibers for a game whose fibers the SDK's rexcrt hooks cannot take
  (`RENUT_GUEST_FIBER_SWITCH_HOOK`, `guest_fibers_host`, off; from lp3-nx).
- Ports 527-530 (from mw3-nx v1.0.1): stderr's kept bytes under a lock of their own; a host session's XSESSION_INFO
  and nonce filled, XSessionLeave and XNetCreateKey (`mw3_xgi_session_info`); single-level CPU 3D textures
  hashed whole (`mw3_texture_3d_whole_hash`); tiled levels untiled and swapped in one pass (`mw3_untile_fused`).
- Port 531: a guest thread without a processor mask can report its creator's hardware thread, as the XDK says the console
  keeps it (`mw3_thread_cpu_inherit`, off; from mw3-nx).
- Port 532: port 478's preshader off by default (`ssasr_gpu_preshader`, `ssasr_gpu_preshader_rcp`): they move GPU work
  onto the render thread (PGR3's console: +1.5 ms and +0.51 ms a frame); the 32 MB reciprocal model only with the second on.
- Ports 533-535 (from wwe2k14-nx): the read caches key files by their absolute path (`io_cache_id_absolute`); a stale
  stashed kernel handle replaced and a critical section's stash cleared at its initialisation (`kernel_stale_stash_check`);
  uam patch 10 (an inverted zero test of a SET_AND / SET_OR no longer folded), DKSH cache tag bnx6.
- Port 536: the kick copies (`sasrt_renut_kick_stream_copies`, off) also cover the vertex fetch data (bone palettes,
  instance data) and replayed recordings (`sasrt_renut_kick_fetch_notes`, `sasrt_renut_kick_recording_notes`, on; from sasrt-nx).
- Port 537: the DKSH cache sync thread is no longer detached (libnx has no thread detach: the game closed at its first
  stored run-time compile); tools/nvir_equiv.py, shader_equiv.py, renut_ab_pairs.py, deko3d_variant_cache.py --drop (from pgr3-nx).
- Port 538: pgr3-nx's exact GLSL passes in the default (nan7e3, selarm, switchif, dowhile2, vfetchbound); selconst and
  negabs out of it, tools/glsl_pass_exclude.txt for per-shader exclusions.
- Port 539: pgr3-nx's three exact uam passes (select arms, constant selects, early discards), on, each with a key.
- Port 540: MSAA and SMAA per mode (`msaa_level_handheld` / `_docked`, `banjo_renut_smaa_handheld` / `_docked`; the base
  menu's rows split), the right stick as the accelerator (`input_right_stick_throttle`, off; from pgr3-nx).
- Ports 541-544 (from wwe2k14-nx): volatile streams hashed at every 16th conversion and tiny colour resolves copied;
  DLC packages' tree from an index on disk and an audio gap counter; float depth as 24-bit unorm, the rumble
  shaper and a widened physical allocation (all off); type-0 fetch constants by base page (off, with a census).
- Port 545: `ssasr_gpu_fetch_scale_spec` and `ssasr_gpu_texel_step_size` off by default (PGR3's console: slower on the
  render thread and the GPU on the grid, no gain in a race).
- Ports 546-549 (from fnxf_xiii-2): untransformed one-tile draws in screen coordinates; a DLL asked for under another
  path is the loaded one; save folders listed in one directory read on the Switch; file reads wait for memexports
  over their buffer (off).
- Port 550: a depth target's stencil taken from the colour drawn over its EDRAM (`renut_edram_stencil`, from fnxf_xiii-2);
  port 395's real occlusion queries keep the renderer's own draws out of an open query.
- Ports 551-552 (from vivapinata-nx): uam takes 32 vertex inputs (was 16; the same DKSH for every shader that compiled
  before); `input_single_player` (off) makes every controller player 1.
- Port 553: the game's achievements written to achievements/names.toml beside the unlock file (`achievements_names_file`, on),
  for PortZone (GitHub issue 2).
