# Development notes: rekordbox under a patched GE-Proton

## Goal

Run the Windows build of rekordbox 7 on Omarchy with full functionality:
library, playback, USB export, and **every controller/player rekordbox supports**
(starting with the DDJ-FLX4 and DDJ-FLX10 we own). It must survive rekordbox
self-updates and GE-Proton updates without manual work.

## Current state (2026-11-22)

Working:
- rekordbox 7.2.20 runs under GE-Proton11-11 called directly (`proton run`, no Steam client).
- Sign-in, self-update (7.2.19 → 7.2.20 in-prefix), empty library created, main window usable.
- Launcher picks newest GE-Proton and newest installed rekordbox automatically.

- **Patched GE-Proton built** (`GE-Proton11-11-rekordbox` in `compatibilitytools.d`, hard-linked copy of
  GE-Proton11-11 + our rebuilt modules); launcher prefers it. With it, Wine reports the USB stick as
  REMOVABLE / FAT32 / real serial and publishes volume devnodes (2026-11-22).

Not working yet / untested:
- USB export drives: **detected and playing** (2026-11-22) after patch 0011. Proton's setupapi only counts a
  device instance as present if a linked device interface under Control\DeviceClasses names it
  (`is_device_instance_linked`), so 0009's devnodes were invisible until 0011 published one per volume
  (private interface class, so no app is handed an unopenable `\\?\` path).
- `IOCTL_STORAGE_QUERY_PROPERTY` on the stick's volume: FIXED 2026-11-22 by patch 0012 (ntdll). With the
  uaccess rule Wine opens the raw `/dev/sdX` (dosdevices `k::`) and ntdll's `cdrom_DeviceIoControl` answers
  instead of mountmgr: it faked a CD-ROM on an unknown bus and lost the size (`io->Information` overwritten
  by `file_complete_async(.., sz=0)`). 0012 builds the descriptor from sysfs for non-CD block devices
  (removable, BusTypeUsb/Ata/Scsi, vendor/model). rbdevcheck now: `removable=1 bus=Usb(7) ret=60`.
- Stale drive letters: sticks unplugged while no Wine session runs keep their dosdevices links, and
  mountmgr turns them into phantom removable volumes at the next start (seen: G/H/I/J, the same stick
  twice). The launcher now prunes letters whose raw device is gone or whose mount dir isn't mounted,
  before launch and only when rekordbox isn't running. Empty card-reader slots (D/E/F) stay, as on Windows.
- `tools/rbdevcheck.c`: Windows-side diagnostic doing rekordbox's detection steps (drive type, FS, serial,
  storage query, GUID_DEVCLASS_VOLUME enumeration + PDO names). Use in automated tests.
- Track playback speed/audio through PipeWire: untested.
- FLX4 / FLX10 detection: untested (expected to need patches, see below). Rebuild with
  `bin/build-rbproton --force` first: the hand build lacked the wineusb PE half (see Build).
- "Freeze" (picture stuck, clicks ignored): SOLVED 2026-11-22, see "Frozen window" below. Auto-recovered
  by `bin/rekordbox-unjam-watch`; manual `rekordbox --unjam`.
- One high-priority thread at ~60-80% CPU while idle: JUCE's vblank thread in DXVK's busy-waiting
  `WaitForVBlank` (see below). Harmless but costs power; not fixed.

## Layout

| Path | What |
|---|---|
| `bin/rekordbox` | Launcher (symlinked to `~/.local/bin/rekordbox`). `--install X.exe`, `--run CMD` (uses `runinprefix`, doesn't wait for rekordbox), `--unjam` (rbwincheck --fix). Disables FwUpdateManager on every launch. |
| `bin/rekordbox-unjam-watch` | Sidecar started by the launcher: after Hyprland monitor add/remove, runs `rekordbox --unjam`. Log: `~/.local/state/rekordbox-proton/unjam.log`. |
| `tools/rbwincheck.exe` | Lists top-level windows as Win32 sees them (visible/enabled/modal, rect vs virtual screen); `--fix` moves visible off-screen rekordbox windows back. Works while rekordbox runs. |
| `desktop/rekordbox-proton.desktop` | Menu entry (symlinked into `~/.local/share/applications`). |
| `system/` | Root-owned files, installed with `pkexec sh system/install.sh`. |
| `~/.local/share/rekordbox-proton` | Wine prefix (`STEAM_COMPAT_DATA_PATH`). Library: `pfx/drive_c/users/steamuser/AppData/Roaming/Pioneer/rekordbox/`. |
| `~/.local/state/rekordbox-proton/run-*.log` | Launcher logs (last 5 kept). |
| `~/.config/hypr/hyprland.lua` | rekordbox window rules (class `steam_app_0`). |

## What we learned

### Launching
- `proton run` needs `STEAM_COMPAT_DATA_PATH`, `STEAM_COMPAT_CLIENT_INSTALL_PATH`, `SteamAppId=0`, `SteamGameId=0`.
- Window class comes from `SteamAppId` → `steam_app_0` (SteamGameId doesn't change it).
- `proton run` blocks until the whole Wine session ends; use `runinprefix` for side commands.
- The patched-Wine package (MrNorm/rekordbox-wine, Wine 11.18) crashed rekordbox 7.2.19 ~5 s after start
  (their issue #10); removed in favour of GE-Proton.

### "Unable to open the database file" / 0-byte master.db / "Preparing..." hang: SOLVED
- `master.db` is created and owned by **rekordboxAgent** (Electron app in
  `rekordbox <ver>/rekordboxAgent-win32-x64/`), launched by rekordbox with `--db-path` and `--dp`.
- VS Code (and Claude Code inside it) exports `ELECTRON_RUN_AS_NODE=1`. Inherited through Proton, it
  turned rekordboxAgent into plain Node, which exited at once → no DB.
- Fix: launcher `unset`s `ELECTRON_RUN_AS_NODE ELECTRON_NO_ATTACH_CONSOLE ELECTRON_OZONE_PLATFORM_HINT`.
- Agent log: `AppData/Roaming/Pioneer/rekordboxAgent/log.log`.

### Input / windows under Hyprland: SOLVED
- Dialogs ignored clicks / cursor got stuck: Wine bouncing focus to owner window, JUCE drop-shadow popups
  becoming separate floating windows over dialogs, GE-Proton's Xalia crashing.
- Fixes: prefix registry `HKCU\Software\Wine\X11 Driver` `UseTakeFocus=N`, `GrabPointer=N`,
  `GrabFullscreen=N`; `PROTON_USE_XALIA=0`; Hyprland rules: `focus_on_activate=false` for `steam_app_0`,
  and `no_follow_mouse/no_initial_focus/no decorations` for untitled floating `steam_app_0` windows.
- Dialogs sometimes open off-screen (negative coords). Move with
  `hyprctl dispatch 'hl.dsp.window.move({ x = .., y = .., window = "address:0x.." })'`.
- Upstream fix for the shadow popups is patch 0005 (winex11: don't hand popups to the WM).

### Frozen window (picture stuck, clicks do nothing): SOLVED 2026-11-22
- Cause: a modal dialog (that time: Preferences) whose Win32 rect lay entirely outside Wine's virtual
  screen. winex11 never maps such a window (`get_desired_wm_state()` in `winex11.drv/window.c` returns
  `WithdrawnState` when `is_window_rect_mapped()` fails), so X/Hyprland never sees it, but Win32 has it
  visible + modal → main window disabled → no input, nothing changes on screen. Process healthy.
- How a dialog gets there: when a monitor drops out (G8 HDMI FRL failure on screen wake: kernel
  "HDMI FRL link training failed", Hyprland FALLBACK output), Hyprland moves windows keeping their
  monitor-relative offset. Measured with notepad on a headless output: after removal it sat at
  (-1072,-523) on a hidden workspace. A smaller dialog at such an offset is fully off-screen.
- Proof: the live jam cleared when a headless output was added (virtual screen grew to cover the dialog,
  Wine mapped it, Hyprland showed it on the active workspace). A test window created at x=6000 was
  Win32-visible but never mapped; `rbwincheck --fix` moved it and Hyprland mapped it at once.
- Fix: `bin/rekordbox-unjam-watch` (launcher sidecar) runs `rekordbox --unjam` 4 s after the last
  monitoradded/monitorremoved event (verified: fired 13 s after a headless add/remove). Manual: run
  `rekordbox --unjam`. Proper upstream fix would be in winex11 (map visible windows off the virtual
  screen except the -32000 minimized parking spot), not done.
- Not the cause: JUCE/DXVK vblank. JUCE 8 repaints only from a per-monitor `VBlankThread`
  (`IDXGIOutput::WaitForVBlank`); DXVK's version is a sleep to the next estimated vblank that busy-waits
  the last `4*granularity + period/6` (util_sleep.cpp). That thread (nice -10, sleeping in
  `poll_schedule_timeout` = Wine's select-based NtDelayExecution) is the constant ~60-80% CPU. The UI
  kept repainting throughout (clock region changed between grim captures).
- Debug tip: `grim -T <hyprctl stableId>` captures a window on a hidden workspace.

### USB export drives: ROOT CAUSE KNOWN, fix pending
rekordbox's EXPORT "Devices" list finds sticks like Windows does:
1. `GetDriveType() == DRIVE_REMOVABLE`
2. `IOCTL_STORAGE_QUERY_PROPERTY` → `RemovableMedia=TRUE`, `BusType=BusTypeUsb`
3. `SetupDiGetClassDevs(GUID_DEVCLASS_VOLUME)` → `SPDRP_PHYSICAL_DEVICE_OBJECT_NAME`, matched against
   `QueryDosDeviceW("G:")`.

Stock Wine/Proton fails all three:
- mountmgr's udisks2 path leaves a USB stick as `DEVICE_UNKNOWN` (MediaCompatibility is empty) → reported FIXED.
- StorageDeviceProperty is hard-coded "fixed SCSI disk".
- No volume devnodes in `HKLM\SYSTEM\CurrentControlSet\Enum`, and setupapi can't read SPDRP_PHYSICAL_DEVICE_OBJECT_NAME at all.

Tried, not enough on its own:
- `system/61-rekordbox-usb-storage.rules` (uaccess on USB partitions): **keep it**. It lets Wine read the
  boot sector, so FS shows FAT32 and the real volume serial (was NTFS / 00000000).
- Disabling Wine's udisks (`DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent`) + `HKLM\Software\Wine\Drives`
  `g:=floppy` → GetDriveType = REMOVABLE, but Devices still empty (steps 2 and 3 still fail).
  This was a test only; it's not in the launcher (it would lose hot-plug).

Fix = patches 0006, 0007, 0008, 0009 from MrNorm/rekordbox-wine (`upstream/patches/`), which document
exactly this with measurements on rekordbox 7.2.18.

### Wine/Proton versions
- GE-Proton11-11 reports **wine-staging 11.0** (+ Proton patches).
- The rekordbox-wine series targets upstream Wine **11.16 / 11.18**. Known renames between 11.15 and 11.16
  that the patches use as context: `device->serial`→`disk_serial`, `harddisk_driver`→`disk_driver`,
  `set_volume_info(.. device ..)`→`unix_device`. So the series needs **backporting to 11.0 context**
  for GE-Proton.

## Plan

### 1. Patched GE-Proton overlay ("rbproton")
Don't rebuild all of Proton. Do what rekordbox-wine's `bin/build-patched-dlls.sh` does, but against
GE-Proton's Wine source:
1. Fetch the exact Wine source GE-Proton11-11 was built from (GE-Proton repo tag → wine submodule +
   protonprep patches).
2. Apply our patch series (rebased to that tree), configure (`--enable-win64`, mingw cross), build only
   the touched modules.
3. Copy GE-Proton to `compatibilitytools.d/GE-Proton<ver>-rekordbox`, overlay the built PE/unix modules,
   verify marker strings (`RBW-*`) are present in what's installed.
4. Launcher prefers the `-rekordbox` build when it exists.
5. Script it (`bin/build-rbproton`) so a new GE-Proton release is one command; refuse to install if any
   patch fails to apply or any marker is missing.

Modules and why:

| Patch | Module | Fixes |
|---|---|---|
| 0001 | dxgi | WaitForVBlank (JUCE 8 paint freeze; may already be OK in Proton/DXVK, verify) |
| 0002 | mmdevapi | event-driven exclusive-mode WASAPI |
| 0003 | winealsa | exclusive-mode audio |
| 0004 | winealsa | MIDI SysEx split → controller authentication (DDJ-400 measured) |
| 0005 | winex11 | menus/drop-shadow popups not given to the WM |
| 0006 | mountmgr (dbus) | removable stick → DRIVE_REMOVABLE |
| 0007 | mountmgr | honest RemovableMedia/BusType |
| 0008 | setupapi | SPDRP_PHYSICAL_DEVICE_OBJECT_NAME readable |
| 0009 | mountmgr | GUID_DEVCLASS_VOLUME devnodes for removable drives |
| 0010 | wineusb | `\\.\HCDn` host-controller devices; without them rekordbox rejects the controller and never opens MIDI |
| 0011 | mountmgr | Proton: publish a volume interface so setupapi counts the devnode as present |
| 0012 | ntdll (unix) | StorageDeviceProperty for disks opened via their unix device (USB stick: removable, BusTypeUsb, real size) |

Note: GE-Proton may use winepulse rather than winealsa for audio by default; check which driver the prefix
uses before deciding where the exclusive-mode patches matter.

### 2. Support every rekordbox-supported device
rekordbox talks to hardware through four channels. Each has to work under Wine:

| Channel | Used for | Linux side | Wine side |
|---|---|---|---|
| MIDI (incl. SysEx) | controls, LEDs, **hardware unlock/auth** | snd-usb-audio / ALSA seq | winealsa MIDI + 0004, wineusb HCD 0010 |
| USB audio | controller's sound card (master/headphones) | snd-usb-audio (class-compliant devices only) | WASAPI → winealsa/winepulse (+0002/0003 for exclusive) |
| HID | jog displays, some newer units (FLX10 screens, CDJ HID mode) | hidraw via `60-pioneer-dj.rules` (uaccess, vendor 2b73; **add 08e4 for older Pioneer**) | winebus hidraw backend |
| Network (Pro DJ Link) | CDJ/XDJ players, DJM mixers, Link Export | normal LAN; firewall/NordVPN may block UDP broadcast 50000-50002 | winsock (should just work) |

Test matrix to build out (owned hardware first, then by request/borrowed):
- DDJ-FLX4: MIDI + class-compliant audio. Owned.
- DDJ-FLX10: MIDI + audio + HID (jog screens). Owned.
- Other DDJ (200/400/800/1000/FLX2/FLX6/REV/GRV etc.), XDJ standalones in controller mode, DJM mixers
  (DVS needs the mixer's audio interface), CDJ/XDJ via Pro DJ Link and USB HID.
- Devices whose Windows audio needs Pioneer's ASIO driver: those only work if Linux snd-usb-audio
  supports them class-compliantly. Record per device.
- Third-party controllers rekordbox supports (some Numark/Rane etc.): MIDI-only path, should follow FLX4.

Per device record: detected? auth/unlock OK? audio out/in? latency? LEDs/displays? Note in `docs/devices.md`.

### 3. Remaining checks
- Playback speed/pitch correct, audio routing via PipeWire.
- Import + play from USB once Devices works; Export to USB (writes `PIONEER/rekordbox/exportLibrary.db`).
- NordVPN: rule out first if online features fail; LAN Discovery is on (needed for Pro DJ Link).
- Memlock/realtime limits for low latency (check `ulimit -l`, rtkit).

### Build: `bin/build-rbproton [--download] [--force] [--check] [GE-Proton tag]` (scripted 2026-11-22)
One command per GE-Proton release. Cache in `~/.cache/rbproton-build/{src,build,logs}/<tag>`.
1. Clone the GE tag (depth 1); fetch the pinned `wine` / `wine-staging` commits (`git ls-tree HEAD wine`).
2. Run only GE's WINE PATCHING section of `patches/protonprep-valve-staging.sh` (cut by its `### (2) WINE
   PATCHING ###` / `### END WINE PATCHING ###` markers), then GE's `.wine-post-source` step
   (`make_vulkan -x vk.xml -X video.xml`, `tools/make_specfiles`). Commit + tag `rbproton-base`.
3. `patches/wine/series` applied with **zero fuzz** (fails the build otherwise), then
   `splice-usbhcd.py rbw-usbhcd.c` (the PE half of 0010, spliced into `wineusb.c`).
4. Out-of-tree `configure --enable-win64 --disable-tests`, `make dlls/<touched>/all` (modules derived from
   what the patches touched).
5. `cp -al` GE-Proton to a temp dir, replace only the rebuilt x86_64 PE + unix files (stripped), rename the
   tool in `compatibilitytool.vdf`, verify marker strings, write `rbproton-build.txt` (stamp = tag + patch
   hashes; rerun is a no-op when unchanged), then swap into `GE-Proton<ver>-rekordbox`. Refuses while
   rekordbox runs from it.
Patches in `patches/wine/` are refreshed against the GE tree (zero fuzz); MrNorm's originals (Wine 11.16+
context) are kept in `patches/wine/upstream/`. 0002/0003 still need rebasing (commented in `series`).

**0010 is two halves.** The patch is only the unix side (`wineusb.so`); the PE side (`\\.\HCDn` device
objects + hub IOCTLs) is `rbw-usbhcd.c`, spliced in by MrNorm's `bin/splice-usbhcd.py`. The first hand build
(GE-Proton11-11-rekordbox before rebuild) skipped the splice, so controllers would have been rejected.
Needs: `mingw-w64-gcc` + Wine build deps (it's a normal Wine configure).

### 5. Release pipeline (goal: new rekordbox release → tested build within a day)
- Clean install on fresh Omarchy: one package, one command (`rekordbox-setup`) for the per-user parts
  (prefix, Hyprland rules, download/run the installer the user provides or fetches from Pioneer).
- Watchers: GE-Proton releases (GitHub API) and rekordbox releases (Pioneer release notes / updater feed).
- On a new GE-Proton: rebuild rbproton (pinned tag), patches must apply with zero fuzz, markers verified.
- On a new rekordbox: install into a scratch prefix, headless/nested-compositor smoke test: launch, agent
  creates master.db, `rbdevcheck` lists a test USB image (loop-mounted FAT32 via udisks), main window
  renders (screenshot diff), plays a demo track (PipeWire null sink capture shows non-silent audio).
- Controller tests need real hardware: a self-hosted runner with FLX4/FLX10 attached (MIDI SysEx auth,
  audio device present). Everything else can run in CI.
- Publish: package version bump + changelog; keep last known-good pair (GE-Proton tag + rekordbox
  version) and let the launcher fall back to it.

### 4. Ship it as an Omarchy package
Goal: an installable package others can use on Omarchy, kept current with each rekordbox/GE-Proton release.
- Do **not** redistribute rekordbox: the user downloads the installer; `rekordbox --install` runs it.
- Package contents: launcher + desktop entry, udev rules (`60-pioneer-dj`, `61-rekordbox-usb-storage`),
  modprobe conf, `patches/wine` (LGPL, keep authorship of MrNorm's patches), `bin/build-rbproton`.
- Patched Proton: either build in the package (PKGBUILD runs the build against a pinned GE-Proton tag) or
  ship prebuilt module overlays per GE-Proton release. Prebuilt is friendlier; needs CI.
- Hyprland rules: can't edit the user's hyprland.lua from a package; ship a snippet + a
  `rekordbox-setup` command that adds it (backup, `hyprctl reload`, `hyprctl configerrors`).
- Release tracking: watch GE-Proton releases (rebuild + marker check, refuse on patch failure) and
  rekordbox releases (smoke test: launch, library, USB devices, controller).
- Name/branding: avoid implying official Pioneer/AlphaTheta software (e.g. `boxrekord`).

### STEMS (track separation)
- Stack: `Demucs3.dll` -> rekordbox's `onnxruntime.dll` (reports 1.18.0, DML build) -> `DirectML.dll` ->
  D3D12 (vkd3d-proton under `proton run`) -> Vulkan. Model `hdemucs.onnx` is not shipped; rekordbox downloads
  it once STEMS is enabled, which needs a plan that includes STEMS (or possibly hardware unlock).
- `rekordbox3.settings`: `TrackSeparationEnable=0`, `Enable4Stems=1` on the Free plan.
- **DirectML works under Proton (2026-11-22)**, measured with `tools/rbmlcheck.c` (rekordbox's own
  onnxruntime + DirectML, model `models/detect_cue_model/samplecnn.onnx`): CPU 9.3 ms; DML device 0
  (RTX 3060 eGPU) 2.1 ms; DML device 1 (Iris Xe) 8.0 ms; both match CPU output (max diff 1e-7).
- Probe gotchas: run it via `rekordbox --install cmd /c <bat>` (= `proton run`, which sets the
  vkd3d-proton/DXVK overrides; `--run`/`runinprefix` falls back to Wine's own d3d12), cwd = rekordbox
  dir or SetDllDirectory (onnxruntime delay-loads DirectML.dll; error 0xc06d007e otherwise), and send
  stdout to a file (proton run doesn't pass the console through).
- Still to verify with an entitled plan: model download, hdemucs ops on DML, real-time 2/4-deck load.

### Random startup crash with an export drive: Wine bug, patch 0013 (2026-12-25)

- **Cause:** rekordbox (`rb::WebInputStreamEx`) starts a background read with `InternetReadFileEx`, stops waiting, closes the
  handle and frees the object. Wine's wininet kept the pointers, and its worker thread wrote the byte count
  into freed memory later. Any code that reuses that memory can be hit.
- **What we saw:** the count (`0x122` or `0x13d`, the size of a web reply) landed in the DeviceSQL object of the export
  drive, 23 ms after that object was created with a correct 0. rekordbox then crashed at `rekordbox.exe+0x280e9ed`
  (7.3.0) when it opened the drive's database.
- The crash leaves `PIONEER/rekordbox/brokendb` on the drive. That marker makes the next launch report a corrupted
  library and offer to delete it, although the database files are intact.
- **Fix:** wininet reads into its own buffer and passes the result on only while the handle is open, under the
  lock that closing it takes. `tests/wininet-late-write` shows the bug on demand.
- **Result:** 20 of 20 launches were clean with the patch, against 12 crashes in 44 launches without it.
- Seen on ARM64 only so far, but the Wine code is the same on x86_64.
- Dead ends: `PROTON_HEAP_ZERO_MEMORY=1` and the FEX settings for memory ordering, x87 and the disk cache all still crashed.
- To test with a drive's files without risking the drive: copy its `PIONEER` folder, link `dosdevices/e:` to the
  copy and `e::` to a real FAT32 device, and start with `DBUS_SYSTEM_BUS_ADDRESS` pointing nowhere, so that Wine's
  drive detection leaves the links alone.

### Graphics memory grows while playing: Mesa bug, worked around by patch 0014 (2026-12-25)

- rekordbox draws its waveforms with `glMultiDrawArrays` from its own memory. Mesa's `u_vbuf_draw_vbo()` draws the parts
  one by one and releases only the last part's 1 MB upload buffer; the others leak, about 100 MB a minute.
- It's not specific to one driver: the Apple driver and zink both leak, in Omarchy's 26.3.0-devel; official 26.3.1 leaks
  as well (tested with zink). Mesa's main branch keeps a list of buffers instead and looks fixed.
- **Workaround:** Wine's opengl32 sends the parts as single draws. Playing one track went from about +100 MB to +1 MB a minute.
- `tests/mesa-multidraw-leak` shows the leak without Wine or rekordbox. Drop the patch once the fixed Mesa is common.

### Freeze while dragging a track: focus fight, patch 0005 (2026-12-25)
- Symptom: the picture that follows the pointer stays on the screen, the clock stops, clicks and closing do
  nothing, the main thread is busy. Seen on GE-Proton 11-19 and 11-20, more often with a busy processor.
- Cause: rekordbox activates that picture, so winex11 made it a managed window. It and the main window then
  took the focus from each other (about 11000 X events in 4 s on Hyprland), and the release of the mouse
  button was never handled.
- Fix: patch 0005 never lets the window manager have a topmost, layered tool popup without a caption or system
  menu, even when it is active. Dragging a track to a deck now also works without a Hyprland window rule.
- Not the cause: Proton's `tabtip.exe`. A stack trace pointed to its UI Automation events, but it also froze
  without tabtip.

### Crash in DXVK's d3d9 while tracks load: patches/dxvk/0001 (2026-12-26)
- Symptom: rekordbox disappears while tracks load. Seen twice on GE-Proton 11-20: write to address 8 in
  `DxvkImage`'s constructor. The memory allocator returned null and DXVK used it without a check.
- Fix: the constructor throws, D3D9 returns `D3DERR_OUTOFVIDEOMEMORY`, and rekordbox carries on.
- Tested with DXVK builds that refuse memory for every Nth picture: unpatched crashes in the same way (N=20),
  patched keeps playing (N=20 and N=5).
- Why Vulkan had no memory isn't proven. Likely the computer was full: rekordbox takes 3.7 to 4 GB with the
  two demo tracks loaded, and that did not grow over 25 s.
- `bin/build-dxvk-d3d9` builds only `d3d9.dll`, from GE's DXVK commit with GE's own patches.

### White strips on menu shadows: patch 0015 (2026-12-26)
- rekordbox shows each shadow as a 1x1 window, enlarges it (Wine fills the new area with white) and draws it
  about 0.1 s later. winex11 then cut the fully transparent rows out of the window's shape before drawing, so
  the white in those rows was never cleared and Hyprland kept showing it.
- Fix: draw first, then cut. A small test program with the same order showed 37 white shadows of 60 before.
  After: 4 of 60, and those are the program's own (it doesn't paint all of a window). In rekordbox, 20 of 20
  menus had no white strip. Clicks on the transparent part should still go through; not tested.

### Open: hang at startup (2026-12-25)
- Seen 3 times on 11-20 in about 80 starts, all three in tests that also dragged tracks right after startup.
  16 starts without drags were fine, which is too few to say that dragging matters. In the one case that was
  examined, the main thread waited forever in `NtWaitForAlertByThreadId`. No stack of the other threads yet.
- Two of those 3 were not examined. They may have been the "Audio Driver" message still open: it blocks the
  main window on purpose, can end up behind it, and the test script clicked too early (fixed 2026-12-26).

### GE-Proton 11-20 check on ARM64 (2026-12-26)
- With the full build: two decks play, 16 drags without a freeze, 8 menus without white strips, no access
  violation in the log. The plan window, INFO window and the audio, plan and cloud preferences are drawn in
  the right place and take clicks. Not checked: the sign-in page (needs signing out) and web pages.
- Starting takes more memory than running: on a 16 GB Mac with other programs open, available memory fell
  below 800 MB in one start.

### Sound delay on ARM64, GE-Proton 11-20 (2026-12-26)
- Pressing play with the mouse until sound arrives in a PipeWire null sink: medians of 59, 72, 87 and 88 ms
  in four runs of up to 25 presses, single values 48 to 257 ms. This includes the pointer and rekordbox's own
  reaction, not the speakers or the FLX10. rekordbox was set to 256 samples (5.8 ms) at 44.1 kHz.
- rekordbox opens the sound device in shared mode with a 10 ms buffer; PipeWire runs it in blocks of 236
  samples (5.4 ms). `PROTON_MMDEV_FAKE_EXCLUSIVE` only affects exclusive mode, so it does nothing here.
- So the sound buffers are the smaller part of the delay, and 0002/0003 (exclusive mode) can't help while
  rekordbox uses shared mode. Through the FLX10 it still has to be measured.

## Gotchas
- Startup news popup (`rekordboxAgent` window, 560x346, frameless) has no close button; on Windows it hides
  on blur, which doesn't arrive under Wine+Hyprland. `bin/rekordbox-dismiss-news` (started by the launcher)
  closes it once within 3 min of launch; `REKORDBOX_KEEP_NEWS=1` disables. Manual: Super+W.
- **FwUpdateManager.exe** (`C:\Program Files (x86)\Pioneer\FwUpdateManager`) is installed with rekordbox as an
  auto-start Windows service (`Services\FwUpdateManager`, was `Start=2`) and checks connected Pioneer hardware
  for firmware. Never flash controller/CDJ firmware under Wine; a failed flash can brick the unit. Do
  firmware updates on real Windows/macOS. Disabled 2026-11-22: service `Start=4`, and the launcher renames
  `FwUpdateManager.exe`/`FwDownloader.exe` to `*.disabled` on every launch (rekordbox updates reinstall them).
- Never run rekordbox from a shell with `ELECTRON_RUN_AS_NODE` set (launcher handles it).
- `pkill -f rekordbox.exe` from a bash command can kill the command itself; use `'[r]ekordbox\.exe'`.
- Don't leave `WINEDEBUG=+file` traces running: one reached 7 GB.
- Hard-killing rekordbox can make it move the library to `Corrupt/`. Close the window instead.
- Old broken library files are kept in `~/.local/share/rekordbox-proton/library-backup-*`.

## References
- MrNorm/rekordbox-wine: patch series + measurements (docs/investigation/THEMES), LGPL patches.
  https://github.com/MrNorm/rekordbox-wine
