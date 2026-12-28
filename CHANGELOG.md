# Changelog

Releases are named after the GE-Proton version they are built on: `GE-Proton11-20-r2` is the second boxrekord
release for GE-Proton 11-20. The [downloads](https://github.com/gigeconomystudio/boxrekord/releases) are for x86_64;
on ARM64 the same fixes come from `bin/build-rbproton-arm64`. All releases so far are pre-releases.

## GE-Proton11-20-r2 (2026-12-28)

### Fixed
- rekordbox no longer freezes when you drag a track.
- rekordbox no longer disappears while tracks load when there is no graphics memory left.
- Menu shadows no longer have white strips.

### Added
- An Arch package, `boxrekord-git`, in `packaging/aur/`. It is not on the AUR yet, and not tested on x86_64.

### Changed
- The ARM64 build uses GE-Proton 11-20 instead of 11-19.
- `rekordbox-decktest` saves its reports in your home folder when it is installed as a package.
- The README says what boxrekord runs on and points to the ready-made builds.

### Known problems
- The fixes were tested with rekordbox on ARM64. This x86_64 build was not tested with rekordbox.
- DDJ-FLX10: volume faders, crossfader, level meters and jog screens are not confirmed.
- Rarely, rekordbox hangs at startup.

## GE-Proton11-20-r1 (2026-12-26)

First release with a ready-made build.

### Added
- A build for each new GE-Proton version, made automatically.
- Support for ARM64, including Apple Silicon.
- `rekordbox-decktest`, which tests a DJ controller and writes a report.

### Fixed
- Random crash at startup, caused by Wine writing to memory that was already freed.
- Memory filling up while playing, caused by a leak in the Mesa graphics driver.
- On ARM64: closing the news popup, the window settings, and `rekordbox --unjam`.

## Before the releases (2026-12-13)

First public version: the launcher, the patched GE-Proton build, and USB export drives.
