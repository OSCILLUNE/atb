# Antonio the Bouncer — private AKAI MPC Sample selector candidate

![Antonio the Bouncer splash, 320 × 240 enlarged 3×](docs/atb-splash-3x.png)

*Native 320 × 240 splash, enlarged 3× without smoothing. [Original size](docs/atb-splash.png).*

Independent local menu and config parser for the SD-card boot selector. The new selector logic and shell dispatcher are project code, not restored source from the earlier binary. The earlier selector source was not located. New hardware access and fixed-size glyph rendering reuse attributed EMUPLER GPL-3.0-or-later support described in PROVENANCE.md. No runtime EMUPLER installation is needed to show the selector.

At card root use autorun.sh and sampleboot/. Place the AArch64 selector as sampleboot/atb; config is sampleboot/selector.cfg. Keep existing application layout. For EMUPLER, retain its unmodified installer autorun at sampleboot/emupler/autorun.sh and its sibling payload directory sampleboot/emupler/emupler/. Back up the entire old card and never merge other autorun layouts by guess.

Up to eight newline-terminated rows: label|relative/autorun.sh|mode. Blank lines and lines beginning with # are supported. Label: up to 24 uppercase letters, digits, spaces or hyphens. Path: relative ASCII letters/digits, dot, underscore, hyphen or slash; each component must be nonempty and cannot equal dot or dot-dot. Paths and labels must be unique. Exactly one stock row: STOCK MPC|-|stock. start-stock reopens stock before handoff; stop-stock preserves the former ArpeggiGator handoff, with stock initially paused. The dispatcher validates, snapshots the tiny config and binary under /run, then confirms the stock executable has one of the two known supported firmware hashes before taking over the screen. No shell eval. The target must be an existing regular file under the card root with no symlink component. Bad config, missing app, selector failure, STOP, and 60 seconds with no selection fall back to stock.

Controls: DATA turn/press, PADs in row order, STOP chooses the explicit stock row. The PAD 1–8 note assignments use the project’s existing MPC SAMPLE mapping. Pads use MIDI channel 10; DATA, PLAY, STOP and K3 use channel 1. Default: 1 SAMPQOL, 2 ARPEGGIGATOR, 3 SAMPLETERM, 4 EMUPLER, 5 STOCK MPC. This is a private candidate; confirm LCD, controls and stock takeover on target firmware with a verified backup before testing a production installation. Build externally with Zig 0.17.1 and LLVM strip: sh build.sh. Verified in the isolated MPC VM through manually invoked autorun: Pad 4 launched EMUPLER, Shift+B3 returned to stock, Pad 5 and STOP returned to stock, and K3 showed five distinct skins. Automatic power-on and physical hardware operation are not asserted by this VM test. A stop-stock child returning with any status causes an idempotent restart of stock; a successful start-stock child may manage stock asynchronously. No firmware, vendor game ROMs or any other app binary is part of the standalone source.

The splash lasts about 1.25 seconds. Turning DATA or pressing DATA, PLAY or
a supported pad dismisses the splash without launching a mod. STOP returns
directly to stock. The launch timeout is unchanged. To regenerate the
embedded bitmap from the supplied source image (Python 3 with Pillow):
`python3 make-splash.py assets/antonio-splash.png splash-art.inc`.

K3 (hardware MIDI CC 18) selects five stepped color skins: DISCO DADDY
(default), PINK DRAMA, LAVENDER QUEER, GENDERFLUID, FABULOUS AF.
The skin is session-only; the selector writes no preference to the card.

Public version: **0.1.0**. The selector footer identifies the exact internal
build. The selected-mod confirmation holds for about 800 ms. STOP cancels it immediately and returns to stock. Stock and failure paths have no added hold.
