<div align="center">

<a href="https://oscillune.github.io/"><img src="https://raw.githubusercontent.com/OSCILLUNE/emupler/main/media/oscillune-home.svg" alt="OSCILLUNE · Studio home" width="172" height="32"></a>

<img src="docs/atb-splash-3x.png" width="480" alt="Antonio the Bouncer splash">

# Antonio the Bouncer

**One SD card. Pick what starts.**

A configurable boot menu for the AKAI MPC Sample.

`MOD SELECTOR` · `DATA / PADS` · `FIVE COLOR SKINS` · `STOCK MPC`

**Version 0.1.0 · Internal build 0.1.0.2 · Physical MPC tested**

[Download ATB 0.1.0](https://github.com/OSCILLUNE/atb/releases/download/v0.1.0/ATB-0.1.0.zip) · [Release notes](https://github.com/OSCILLUNE/atb/releases/tag/v0.1.0) · [Corresponding source](https://github.com/OSCILLUNE/atb/archive/refs/tags/v0.1.0.zip)

[Controls](#controls) · [Installation](#install-on-an-existing-mod-card) · [Configuration](#configure-the-menu) · [Compatibility](#compatibility-and-recovery) · [License](LICENSE)

<a href="https://ko-fi.com/oscillune"><img src="https://raw.githubusercontent.com/OSCILLUNE/emupler/main/media/support-kofi.svg" alt="Support on Ko-fi" width="150" height="36"></a>&nbsp;&nbsp;<a href="https://github.com/sponsors/OSCILLUNE"><img src="https://raw.githubusercontent.com/OSCILLUNE/emupler/main/media/support-github.svg" alt="GitHub Sponsors" width="176" height="36"></a>

</div>

> **Unofficial beta. Back up your entire SD card first.** ATB is an independent OSCILLUNE project, not affiliated with or endorsed by AKAI Professional. It is not firmware. Use at your own risk.

## What it does

ATB is a boot menu for AKAI MPC Sample. Pick one of your already installed mods, or go straight to the original MPC interface. The entries are plain text, so you can change the menu without rebuilding anything.

## Screenshots

<div align="center">
<table align="center">
<tr>
<td align="center" width="50%"><img src="docs/atb-menu.png" width="320" alt="ATB menu with the Disco Daddy color skin and five configured entries"></td>
<td align="center" width="50%"><img src="docs/atb-confirmation.png" width="320" alt="ATB confirmation screen: YOU'RE ON THE LIST."></td>
</tr>
<tr>
<td align="center">Select a mod with DATA or the pads.</td>
<td align="center">Confirmation before the selected mod launches.</td>
</tr>
</table>
</div>

Real 320 × 240 LCD captures from the isolated MPC VM test of internal build 0.1.0.2. The splash above is the native image enlarged 3× without smoothing ([original](docs/atb-splash.png)).

## Controls

| MPC control | Action |
| --- | --- |
| **Turn DATA** | Move through the menu. |
| **Press DATA** (or **PLAY**) | Confirm the highlighted row. |
| **Pads 1–8** | Choose the corresponding configured row. Pads without a row do nothing. |
| **STOP** | Return to stock. If a mod selection is pending, STOP cancels it immediately. |
| **K3** | Pick a color skin. K3 changes colors only and does not launch a mod. |

The splash lasts about 1.25 seconds. Turning DATA or pressing DATA, PLAY, or a mapped pad dismisses it without launching anything. STOP skips straight to stock. After you select a mod, **YOU'RE ON THE LIST.** stays on screen for about 0.8 seconds. Stock and failure paths do not wait. If you leave the menu idle, it returns to stock after 60 seconds.

K3 has five zones, from left to right: **Disco Daddy** (default), **Pink Drama**, **Lavender Queer**, **Genderfluid**, and **Fabulous AF**. Your choice lasts for the session; ATB does not write a color preference to the card.

## Install on an existing mod card

1. **Back up the whole card**, including your projects, samples, existing `autorun.sh`, and the contents of `sampleboot/`. Keep that backup off the card. If possible, test the new setup on a spare card first.
2. Extract **`ATB-0.1.0.zip`** to a temporary folder, not directly onto your card. Check the three installation files against `DEPLOY-SHA256SUMS.txt` before copying.
3. Put **`sampleboot/atb`** and **`sampleboot/selector.cfg`** into the existing `sampleboot/` folder. If either name already exists, back it up and compare before replacing it. **Do not replace, delete, or merge the entire `sampleboot/` folder.**
4. Check that each configured app points to its own existing `autorun.sh`. Once the binary, config and app paths are in place, copy ATB's **`autorun.sh`** to the card root **last**. This is the one existing launch hook you intentionally switch over.
5. Eject the card safely. With the MPC powered off, insert it and start the MPC. Check that you can return to stock before trying your mods.

The archive contains only ATB and its documentation. **SAMPQOL, ArpeggiGator, SampleTERM, EMUPLER, firmware, ROMs and BIOS files are not included.** The mod entries are examples for the layout below; each app must be installed separately, and you must follow its own instructions. ATB does not patch firmware. The mods it launches are separate software and may behave differently.

## Configure the menu

Edit **`sampleboot/selector.cfg`** as plain text with a newline after the last row. Each ordinary row is **`LABEL|relative/path/autorun.sh|mode`**. The order sets the pad shortcuts. You can have up to eight rows total, including exactly one stock row. Blank lines and lines beginning with `#` are ignored.

Default configuration:

```text
SAMPQOL|sampleboot/sampqol/autorun.sh|start-stock
ARPEGGIGATOR|sampleboot/arpeggigator/autorun.sh|stop-stock
SAMPLETERM|sampleboot/sampleterm/autorun.sh|start-stock
EMUPLER|sampleboot/emupler/autorun.sh|start-stock
STOCK MPC|-|stock
```

- **`start-stock`** starts the stock MPC service before handing off to the selected app. This is the default for SAMPQOL, SampleTERM and EMUPLER.
- **`stop-stock`** hands off with stock stopped. This is used for ArpeggiGator in the default configuration. If that entry's script returns, ATB starts stock again.
- **`STOCK MPC|-|stock`** is the default name for the required stock entry. It has no app path and returns to the original MPC interface.

Labels must be unique, up to 24 uppercase letters, digits, spaces or hyphens. App paths must be unique and relative to the card root; use ASCII letters, digits, dots, underscores, hyphens and slashes. Empty path components, `.`, `..`, absolute paths and symlinks are rejected. For EMUPLER, retain `sampleboot/emupler/autorun.sh` and place its unchanged payload alongside it in **`sampleboot/emupler/emupler/`**. Do not copy the EMUPLER launcher over ATB's root launch hook.

## Compatibility and recovery

ATB checks the stock executable against two known firmware fingerprints before it takes over the screen: **1.3.0.12** and **1.4.0.8**. Those are recognized fingerprints, not a promise that every firmware image with those version numbers works. Physical ATB testing so far was on **1.4** only.

| Build or test | What was verified |
| --- | --- |
| **0.1.0.1 · physical MPC** | The selector worked on the project card. ArpeggiGator, SampleTERM and EMUPLER launched; the mod confirmation was too brief. |
| **0.1.0.2 · isolated MPC VM** | The mod confirmation held for 0.801 s before EMUPLER launched; Shift+B3 restored stock. A second run canceled the selection with STOP during the hold and returned to stock. The VM invoked `autorun.sh` manually, so this is not an automatic boot test. |
| **0.1.0.2 · physical MPC** | The owner confirmed the card and software work correctly and approved this build. |
| **SAMPQOL** | Included as a configurable default entry. Its launch was not independently verified in the VM. |

An unknown firmware or invalid config leaves the stock interface alone. If a configured target is missing or a launch fails, ATB returns to stock rather than trying another app. If the menu never appears or you want the old setup back, **power off first**, remove the card and restore your known-good root `autorun.sh` and any selector files you replaced. Alternatively, power up without the mod card to use stock. There is no firmware reinstall step.

## Source and credits

The selector, dispatcher and supporting program code are **GPL-3.0-or-later**. The hardware access and pixel glyphs reuse attributed code from EMUPLER. The Antonio splash was generated for OSCILLUNE; the program license does not grant separate rights to reuse the artwork. See [LICENSE](LICENSE) and [PROVENANCE](PROVENANCE.md).

To build the selector, run `sh build.sh` with Zig 0.17.1 and LLVM strip. To regenerate the embedded splash from the supplied image with Python and Pillow, run `python3 make-splash.py assets/antonio-splash.png splash-art.inc`.

If ATB is useful to you, you can support OSCILLUNE on [Ko-fi](https://ko-fi.com/oscillune) or [GitHub Sponsors](https://github.com/sponsors/OSCILLUNE).

## Also by OSCILLUNE

<table align="center">
<tr>
<td align="center" width="50%"><a href="https://oscillune.github.io/emupler/"><img src="https://raw.githubusercontent.com/OSCILLUNE/emupler/main/media/emupler-catalog-cover.png" height="180" alt="Emupler"></a></td>
<td align="center" width="50%"><a href="https://github.com/OSCILLUNE/hit-speed/blob/main/DOWNLOADS.md"><img src="https://raw.githubusercontent.com/OSCILLUNE/hit-speed/main/media/hit-speed-cover.jpeg" height="180" alt="HIT SPEED"></a></td>
</tr>
<tr>
<td align="center">Retro game launcher and media tools for the AKAI MPC Sample. Load ROMs directly from your SD card.</td>
<td align="center">An original PlayStation homebrew arcade racer with five courses, four drivers and an original soundtrack.</td>
</tr>
<tr>
<td align="center"><a href="https://oscillune.github.io/emupler/">Website ↗</a></td>
<td align="center"><a href="https://github.com/OSCILLUNE/hit-speed/blob/main/DOWNLOADS.md">Downloads ↗</a></td>
</tr>
<tr>
<td align="center"><a href="https://github.com/OSCILLUNE/emupler">GitHub ↗</a></td>
<td align="center"><a href="https://github.com/OSCILLUNE/hit-speed">GitHub ↗</a></td>
</tr>
</table>

<table align="center">
<tr>
<td align="center" width="50%"><a href="https://oscillune.github.io/SampleTERM/"><img src="https://raw.githubusercontent.com/OSCILLUNE/SampleTERM/main/docs/assets/sampleterm-banner.webp" height="180" alt="SampleTERM"></a></td>
<td align="center" width="50%"><a href="https://oscillune.github.io/ArpeggiGator/"><img src="https://raw.githubusercontent.com/OSCILLUNE/ArpeggiGator/main/assets/readme-user-banner.webp" height="180" alt="ArpeggiGator"></a></td>
</tr>
<tr>
<td align="center">A pad-operated root Bash shell and on-device SampleCHECK diagnostics for the AKAI MPC Sample.</td>
<td align="center">Nine musical engines for the AKAI MPC Sample, from arpeggios to generative melodies.</td>
</tr>
<tr>
<td align="center"><a href="https://oscillune.github.io/SampleTERM/">Website ↗</a></td>
<td align="center"><a href="https://oscillune.github.io/ArpeggiGator/">Website ↗</a></td>
</tr>
<tr>
<td align="center"><a href="https://github.com/OSCILLUNE/SampleTERM">GitHub ↗</a></td>
<td align="center"><a href="https://github.com/OSCILLUNE/ArpeggiGator">GitHub ↗</a></td>
</tr>
</table>
