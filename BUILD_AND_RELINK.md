# Build and relink the corresponding source
Antonio 0.1.1.15 selector; Player is exact 0.1.1.14 R2 unchanged in 0.1.1.15.

## Prerequisites
The recorded build platform uses macOS ARM64, Zig 0.17.1, host C compiler, host Cairo development files, GNU-compatible make, shell, tar/gzip and LLVM strip. The supplied Player build script defaults to Homebrew ARM64 Cairo/LLVM paths. Set LLVM_BIN to the alternative directory containing llvm-strip/llvm-nm and CAIRO_PREFIX to the alternate Cairo installation prefix; ensure Zig 0.17.1 and the host C compiler are on PATH. TMPDIR may be set to a writable isolated directory for builds. Zig and host tools are external general-purpose build tools. Use the included source-side license notices. No user media are required.

## Selector
Extract the selector source archive to a clean writable directory:

```sh
tar -xzf antonio-selector-0.1.1.15-source.tar.gz
cd antonio-selector-0.1.1.15
export PATH="/opt/homebrew/opt/llvm/bin:$PATH" # or your LLVM bin directory
```
Its top-level directory contains selector.c, GPL license, vendor/minimp3, configuration, autorun, generated splash and QR includes, and their generation scripts. The splash illustration and generated include are provided as project build inputs under GPL-3.0-or-later to the extent of the project owner’s rights, including downstream copy, modification, rebuild and redistribution. The separate theme recording is not required for compilation. Existing exact generated includes can be built without regeneration. If regenerating, make-splash.py uses Pillow and make-qr.swift uses macOS CoreImage.
Run from the extracted selector root with a matching toolchain:
```sh
sh build.sh
shasum -a 256 sampleboot/atb
```
The exact recipe targets aarch64-linux-gnu.2.33 and strips unneeded symbols. The root autorun.sh and sampleboot/selector.cfg are installation/control fixtures, not a preconfigured physical card.

## Player and FFmpeg
From the directory containing the supplied source archives and build-player.sh, create a new work directory:
```sh
mkdir -p work/player-source work/player-licensing/source-inputs
tar -xzf antonio-player-0.1.1.14-app-source.tar.gz -C work/player-source
cp emupler-studio-ffmpeg-7.1-source.tar.gz work/player-licensing/source-inputs/
cp build-player.sh work/player-licensing/
sh work/player-licensing/build-player.sh
```
The script extracts the included FFmpeg tree, executes its build-five.sh, produces static libraries, generates Player artwork via host Cairo, compiles application source against FFmpeg, links the five static libraries using the aarch64-linux-gnu.2.34 Zig target and prints the stripped ELF path and SHA-256. It performs no downloads. The source packaging omitted upstream tests/ref and media-suffix members; clean offline compilation of the five libraries succeeded with the included source. The build recipe applies HAVE_SYSCTL=0 to generated config.h for Zig’s Linux sysroot; this is a build configuration change, not a local modification of decoder source. The application archive name remains 0.1.1.14 because these exact R2 source bytes produce the unchanged Player used in 0.1.1.15.

For a modified FFmpeg build, extract the original FFmpeg archive into a separate clean workspace. Modify the required library source there, preserve the relevant notices, and re-create an archive with the same top-level directory emupler-studio-ffmpeg-source/ and source/build inputs. Replace only the working copy of the archive in work/player-licensing/source-inputs/ (never the official reference archive). Re-run the build script. It builds fresh libraries from the modified source and relinks the application without requiring previous object files. Verify and install the new ELF separately. A modified build need not match the official binary hash. The archived historical README-STUDIO.md and relink-standalone.py are inherited Studio references, not this recipient build procedure; the latter expects old build objects and is not required for this source-based relink.

The supplied Zig runtime source supplement preserves the exact installed compiler_rt source family and relevant startup/copyright materials, not a replacement for the external Zig compiler. Source archives and build script hashes are in SOURCE-SHA256SUMS.txt. The source staging was verified by hash and archive member comparison. A clean offline 0.1.1.15 recipient rebuild produced bit-identical selector and Player binaries. An additional scratch FFmpeg diagnostic-string modification was compiled and relinked into a distinct stripped Player ELF containing that marker; no production artifact was changed.

## Install self-built binaries and roll back
This project supports AKAI MPC Sample firmware **1.4.0.8** only. Make a full off-card backup before any change, including the complete root autorun.sh, sampleboot/ tree (including the configuration and state files) and user media. Prefer a separate SD test card. Retain the original binaries somewhere off the card. Do not mix an unrelated autorun layout with this project.

With MPC powered off, mount the test SD on the build host. Use its actual mount location, not a guessed device. The layout is the SD root autorun.sh, sampleboot/atb, sampleboot/selector.cfg, optional sampleboot/atb-player and optional sampleboot/antonio.mp3; user-authorized media go in player/ at the SD root. For a fresh installation use the supplied installer layout and configuration; install only your rebuilt executables to sampleboot/atb and sampleboot/atb-player respectively, preserving the rest.

For an existing Antonio test card, copy the rebuilt selector from the extracted source tree's sampleboot/atb and Player from the path printed by build-player.sh. Compare hashes against your intended build before writing; a modified build is expected to differ. Replace only the named files on the test SD. Keep root autorun.sh and sampleboot/selector.cfg unchanged unless intentionally installing your own corresponding modified sources/config. Do not use symlinks. The wrapper validates the supported stock firmware fingerprint, copies its selected executables into temporary runtime storage, applies executable permissions and starts them. It does not impose a signature or checksum allowlist on the rebuilt Antonio binaries. No vendor firmware file is written. The project’s installation procedure does not require a separate project signing key. Safely eject the card and boot. Verify stock return using the stock tile or SHIFT+B3 twice. On failure power off, restore the original backed-up binaries/config/autorun on the test card, or remove that test card and reinsert your original unmodified card. Do not alter the firmware to bypass the supported-version check.

These installation steps were verified by inspection of the exact wrapper and supported-device test evidence accepted by the project owner; this recipient-build task did not make a physical device change.
