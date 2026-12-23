# Antonio the Bouncer source provenance
- New original menu.c/.h, selector.c, autorun.sh, selector.cfg, tests and docs. No original selector binary copied into this product.
- hw.c/h and pixel.h copied verbatim from the project's EMUPLER v0.2.0.69 source replay tree. Original SPDX GPL-3.0-or-later and companion GPLv3 license text retained.
- Zig target sysroot Linux DRM/ALSA headers and LLVM strip are external tools.

## Splash
The supplied Antonio the Bouncer illustration was generated for OSCILLUNE with
OpenAI image generation and is included for this private project review.
No blanket license for standalone reuse of the illustration is asserted here.
The surrounding program retains its existing GPL license. The program's
title overlay is rendered at 320×240 with the attributed pixel glyphs.

MPC input follows the project's existing EMUPLER 0.2.0.69 controller mapping
(`controller_map.h`, `emupler_game_direct.c`, `pler_mpc.c`). Channel 10
Pad 4 on note 82 was also confirmed by isolated MPC VM reproduction; note 82
on channel 1 is PLAY and is routed separately.
