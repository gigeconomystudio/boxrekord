# boxrekord

Run the Windows build of rekordbox 7 under a patched GE-Proton, without the Steam client.

> **Work in progress.** This is pre-release: there is no v1 yet. The library, playback and USB export
> drives work; DJ controller support is still being built. **DDJ-FLX10 support is only partly working**,
> and v1 will wait for it.

## What works

Tested with rekordbox 7.2.20 on GE-Proton11-12:

- Launch, sign-in, in-prefix self-updates, and the library.
- USB export drives: detected as removable FAT32 volumes with their real serial, and playable.
- DirectML (ONNX Runtime) on NVIDIA and Intel GPUs.
- Recovery from a dialog stranded off-screen after a monitor drops out (`rekordbox --unjam`, run
  automatically by a watcher).
- Auto-dismissing the startup news popup.

## Known gaps

- **DDJ-FLX10:** partly working. On ARM64, playback, master and headphone sound, the cue button, hot cues,
  performance pads and Release FX work. Volume faders, crossfader, level meters and jog screens are not
  confirmed.
- **Startup crash with an export drive plugged in (seen on ARM64):** rekordbox can crash about 5 seconds after its
  window opens, on some launches. It then marks the drive's library as damaged and offers to delete it at the
  next start: **decline**, and back up the drive's `PIONEER` folder first. Until this is fixed, start
  rekordbox without the drive.
- **Graphics memory grows while playing (seen on ARM64):** about 7 GB in 75 minutes. Quitting frees it.
- **DDJ-FLX4:** untested on the current build.
- Patches 0002, 0003 and 0005 are not yet rebased onto the GE-Proton tree.
- One idle thread busy-waits in DXVK's `WaitForVBlank` (harmless, but costs power).
- STEMS is untested.

## ARM64 and Apple Silicon

Tested with rekordbox 7.3.0 and GE-Proton11-19 on an M1 MacBook Air (Omarchy). Use the same steps as below,
but build with `bin/build-rbproton-arm64`, which downloads what it needs. On kernels with 16K pages, such as
Apple Silicon ones, the launcher also needs `userpages`, to give Wine 4K pages.

## Layout

| Path | What |
|---|---|
| `bin/rekordbox` | Launcher. Picks the newest patched GE-Proton and the newest installed rekordbox. `--install X.exe` runs an installer, `--run CMD` runs a command in the prefix, `--unjam` recovers off-screen dialogs. |
| `bin/build-rbproton` | Builds `GE-Proton<ver>-rekordbox` from a GE-Proton release plus `patches/wine`, then verifies the patches landed. |
| `bin/build-rbproton-arm64` | The same for ARM64, run on an ARM64 computer. Installs `GE-Proton<ver>-aarch64-rekordbox`. |
| `bin/rekordbox-unjam-watch` | Watcher started by the launcher: runs `--unjam` when a monitor is added or removed. |
| `bin/rekordbox-dismiss-news` | Closes the startup news popup. |
| `patches/wine/` | The Wine patch series (`series`), rebased to apply with zero fuzz. Originals are in `upstream/`. |
| `system/` | udev rules and a modprobe config, installed as root by `system/install.sh`. |
| `desktop/` | Desktop menu entry. |
| `tools/` | Windows-side diagnostics (USB drive detection, ML runtime, window list). Build with MinGW. |
| `docs/NOTES.md` | Everything learned so far: causes, measurements and fixes. |

## Quick start

1. Install GE-Proton into `~/.local/share/Steam/compatibilitytools.d/` and the Wine build dependencies.
2. Build the patched Proton:
   ```bash
   bin/build-rbproton --download
   ```
3. Install the udev rules and modprobe config (as root):
   ```bash
   sudo sh system/install.sh
   ```
4. Put `bin/rekordbox` on your `PATH` (for example a symlink in `~/.local/bin`), then run the
   rekordbox installer you downloaded from its publisher:
   ```bash
   rekordbox --install ~/Downloads/Install_rekordbox_x64.exe
   ```
5. Start it with `rekordbox`.

**Never let rekordbox update controller firmware through this setup.** The launcher disables the
firmware update service on every launch; decline any update prompt you still see.

## Building the diagnostic tools

```bash
x86_64-w64-mingw32-gcc -O2 -o tools/rbdevcheck.exe tools/rbdevcheck.c -lsetupapi
```

The other tools build the same way; `rbmlcheck.c` uses the headers in `tools/include`.

## Credits

Several Wine patches and the USB host-controller work build on
[rekordbox-wine](https://github.com/MrNorm/rekordbox-wine) by MrNorm. See `NOTICE`.

## License

LGPL-2.1-or-later, matching Wine. See `LICENSE` and `NOTICE` for third-party parts.

rekordbox is a trademark of AlphaTheta Corporation. This project is not affiliated with or endorsed by
AlphaTheta or Pioneer DJ, and contains no rekordbox code or binaries.
