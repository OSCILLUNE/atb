<div align="center">

[OSCILLUNE · Studio home](https://oscillune.github.io/)

# Antonio the Bouncer

<p align="center">
<img src="docs/atb-hero-hires.jpg" width="480" alt="Antonio the Bouncer promotional artwork">
</p>

**One SD card. Pick what starts.**

A configurable boot menu and local media player for the AKAI MPC Sample.

`MOD SELECTOR` · `DATA / PADS` · `18 COLOR SKINS` · `AUDIO / VIDEO PLAYER` · `STOCK MPC`

**Version 0.1.1 · Build 0.1.1.15 · Beta**

[Releases](https://github.com/OSCILLUNE/atb/releases) · [Installation](#installation) · [Controls](#selector-controls) · [Configuration](#configure-the-menu) · [Player](#antonio-player) · [License](LICENSE)

[Support on Ko-fi](https://ko-fi.com/oscillune) · [GitHub Sponsors](https://github.com/sponsors/OSCILLUNE)

</div>

> **Unofficial beta. Back up your entire SD card first.** Antonio is independent software by OSCILLUNE and is not affiliated with or endorsed by AKAI Professional. It is not firmware. Use exclusively at your own risk; OSCILLUNE is not responsible for lost data or damage arising from its use.

## What it does

Antonio lets you choose which already-installed application opens from your SD card, or return to the original MPC interface. Choose an entry with DATA or the illuminated pads. Organize up to 32 entries over balanced pages, hide entries without deleting them, and customize the interface with 18 color skins. An optional standalone Player plays local audio and video from the same card.

The menu is plain text; changing entries does not require rebuilding Antonio. No firmware, third-party mods, ROMs or BIOS files are included.

## Screenshots

<p align="center">
<img src="docs/atb-menu.png" width="250" alt="Boot selector">
<img src="docs/atb-settings.png" width="250" alt="Selector settings">
<img src="docs/atb-on-the-list.png" width="250" alt="Gold YOU’RE ON THE LIST confirmation screen">
</p>

Native LCD captures from the firmware VM. The header is separate promotional artwork generated for OSCILLUNE using Gemini.

## Compatibility

**AKAI MPC Sample firmware 1.4.0.8 only.** Antonio checks for the exact recognized firmware before taking over the screen. Firmware 1.3 and unknown firmware builds are not supported and are left untouched by the dispatcher.

This is still beta software. The selector and Player have been exercised in controlled MPC VM tests and native renderer tests. The Player's format coverage is described below; neither a recognized firmware version nor a listed filename extension guarantees compatibility with every mod, file, SD card or physical audio setup. The project owner has confirmed physical-device testing and accepted build 0.1.1.15 for release. That acceptance is not an exhaustive compatibility certification or proof of every media encoding, physical audio fidelity, permanent erasure or shutdown scenario.

## Installation

1. **Back up the whole SD card**, including projects, samples, the existing root `autorun.sh`, and the entire `sampleboot/` folder. Keep the backup off the card. Use a spare test card if possible.
2. Extract the Antonio distribution into a temporary directory, not directly onto your card. From the extracted archive root, run `shasum -a 256 -c DEPLOY-SHA256SUMS.txt` (macOS) or `sha256sum -c DEPLOY-SHA256SUMS.txt` (Linux). Every listed file must pass. If any file fails or is missing, stop and obtain an intact release archive.
3. On an existing mod card, move or copy the existing root `autorun.sh` to a safe backup location. Do not mix it with Antonio's root launcher. Preserve the existing `sampleboot/` folder and each mod's files; do not overwrite or delete the entire folder.
4. Copy the individual Antonio files into `sampleboot/`: `atb`, `selector.cfg`, and the complete `atb-licenses/` directory, which is required even if you do not use the Player. Copy the optional Antonio menu song `antonio.mp3` and optional Player binary `atb-player` if you want those features. If upgrading, preserve and compare your existing `selector.cfg` before replacing it; retain backups of `atb-settings.conf` and `atb-hidden.cfg` if present. Do not copy saved state from another card.
5. Check every configured mod path against its own installation instructions. Remove or hide example menu entries for mods not installed on your card; keep exactly one stock entry. Copy Antonio's new root `autorun.sh` **last**, after the binary, configuration and app paths are in place.
6. Safely eject the card. With the MPC powered off, insert the card and start it. First confirm that you can return to STOCK MPC, then try your installed mods individually.

The resulting layout looks like this (example; the apps underneath `sampleboot/` are installed separately):

```text
SD:/
├── autorun.sh
├── sampleboot/
│   ├── atb
│   ├── selector.cfg
│   ├── atb-licenses/               (required, even without Player)
│   ├── antonio.mp3                 (optional menu song)
│   ├── atb-player                  (optional)
│   ├── atb-settings.conf           (saved settings, if present)
│   ├── atb-hidden.cfg              (saved hidden entries, if present)
│   ├── sampqol/autorun.sh          (separate mod)
│   ├── arpeggigator/autorun.sh     (separate mod)
│   ├── sampleterm/autorun.sh       (separate mod)
│   └── emupler/
│       ├── autorun.sh              (separate mod)
│       └── emupler/                (its unchanged payload)
└── player/                         (optional, your own local media)
```

SAMPQOL, ArpeggiGator, SampleTERM and EMUPLER are examples, not bundled applications. Their own installation instructions and compatibility requirements still apply.

## Selector controls

| MPC control | Action |
| --- | --- |
| Turn DATA | Move through the visible list. |
| Press DATA or a mapped pad | Start the highlighted or corresponding visible entry. Pads without an entry do nothing. |
| PAD BANK or + / − | Switch pages. Pages wrap. |
| PLAY | Start/loop the Antonio menu song if installed. |
| STOP | Stop and reset the menu song. It does **not** quit to stock. |
| B1 | About Antonio, exact build number and OSCILLUNE website QR. |
| B2 | Show/hide hidden entries. |
| B3 | Open Settings; return from submenus. |
| Hold SHIFT and press B3 twice within 3 seconds | Quit Antonio to stock. Release B3 between presses. |
| K3 | Preview a color skin for the current session. |
| SAMPLE SELECT | Hide or unhide the selected mod. |
| ERASE | Open entry management; see the warning below. |
| SAMPLE | Open the optional standalone Player. |
| Main volume | Control menu song volume. |

The optional song is not required for boot selection; if absent or unreadable its playback is unavailable. If the optional Player binary is absent, SAMPLE reports PLAYER UNAVAILABLE. The splash is normally displayed for approximately 1.25 seconds. The stock-return countdown starts automatically (20 seconds by default); deliberate input cancels it for that session. Select **STOCK MPC** at any time from HOME to leave Antonio. Selecting a mod shows its farewell message before handoff.

### Settings and manual

Press B3 from HOME and use DATA or + / − to select a setting. Press DATA to edit; turn DATA or use + / − to change the value, then press DATA again to save it. B3 cancels an uncommitted edit or goes back.

- **Organize:** FIXED has up to five entries per page; AUTO has up to eight, with balanced pages. Pad lighting identifies selectable slots.
- **Skin:** 18 palettes, including Antonio's five original colors and 13 palettes from EMUPLER. K3 previews a skin; explicitly save it in Settings to keep it after reboot.
- **Stock timeout:** OFF, or 5–60 seconds in five-second steps (default 20).
- **Manual:** Six built-in pages, covering boot/navigation, Settings, safe boot, entry management, hidden entries and Player. Turn DATA or use + / − to change pages, B3 to return.

### Rear power button

On the supported rear-power input, a short press opens a confirmation dialog, defaulting to **NO**. In the selector, turn DATA or use + / − (or pads 1/2) to choose NO/YES, then press DATA. B3 cancels. After an explicit YES, Antonio attempts to display **POWERING OFF** before the dispatcher requests shutdown, provided the screen remains available. This final notice has been verified in native renderer tests, not by powering off physical hardware. There is no front-panel shutdown shortcut. If the dedicated power input is unavailable, the original power behavior is not replaced.

## Configure the menu

Edit `sampleboot/selector.cfg` using a plain-text editor. Save ASCII text (no BOM, no rich-text formatting) with LF line endings and a final newline. Each ordinary row has the form:

```text
LABEL|relative/path/autorun.sh|mode
```

Default configuration:

```text
SAMPQOL|sampleboot/sampqol/autorun.sh|start-stock
ARPEGGIGATOR|sampleboot/arpeggigator/autorun.sh|stop-stock
SAMPLETERM|sampleboot/sampleterm/autorun.sh|start-stock
EMUPLER|sampleboot/emupler/autorun.sh|start-stock
STOCK MPC|-|stock
```

- Up to **32 entries total**, including exactly one stock row. The order determines pad shortcuts on each page. Blank lines and lines beginning with `#` are ignored.
- Labels must be unique, readable and at most 24 characters: uppercase ASCII letters, digits, spaces and hyphens.
- App paths must be unique (case-insensitive comparison), relative to the card root, no more than 240 characters. ASCII letters, digits, dots, underscores, hyphens and slashes are allowed. Empty components, . and .. components, trailing dots, absolute paths and symlink targets are rejected.
- `start-stock` starts the stock MPC service before handing off to the selected app. This mode is used by SAMPQOL, SampleTERM and EMUPLER in the example.
- `stop-stock` hands off with stock stopped. This is used for ArpeggiGator in the example; if its script returns, stock is restored.
- `STOCK MPC|-|stock` is the required stock entry in the example; it has no app path. Its label may be customized within the label rules.

For EMUPLER, keep its launcher and payload together under `sampleboot/emupler/`, as shown in the layout. Do not replace Antonio's root `autorun.sh` with EMUPLER's launcher. Install only software you trust, and follow the instructions of each app.

### Hide, remove or erase an entry

**Prefer hiding or removing from the list. Never use ERASE FROM SD merely to declutter the menu.**

- **Hide:** SAMPLE SELECT hides the highlighted mod without deleting files or changing the canonical menu list. Press B2 to display hidden entries; an H marker identifies them. Highlight one and press SAMPLE SELECT to unhide it. The stock entry cannot be hidden. Hidden state is saved separately.
- **Remove from list:** Press ERASE and choose REMOVE FROM LIST. This changes the menu configuration but keeps the mod files. You can later restore the entry by editing the config.
- **ERASE FROM SD:** Permanently deletes the dedicated mod directory and removes its entry. **All files in that directory can be lost, including anything you saved there.** This is only intended for dedicated mod directories immediately beneath sampleboot/; shared and nested targets are refused. An N marker indicates a nested entry. Stock cannot be removed or erased.

Both removal options require an explicit confirmation, with NO selected by default. Choose YES using DATA turn or + / − (or pad 2) and then press DATA to confirm. B3 cancels. If a filesystem problem interrupts the operation, do not assume that deletion was rolled back or complete; inspect the card and restore from your off-card backup if necessary.

## Antonio Player

Put your own authorized audio and video files directly into the card-root `player/` folder (shown as SD:/PLAYER/ on screen). It is not inside `sampleboot/`. The standalone library scans this folder, not subfolders, and lists up to 256 recognized files alphabetically. It does not play network streams or external playlists. Press SAMPLE from HOME.

### File support

| Type | Recognized filename extensions |
| --- | --- |
| Audio | MP3, FLAC, OGG, OPUS, M4A, AAC, WAV |
| Video | MP4, M4V, MKV, WebM, AVI, MOV, MPG, MPEG, TS |
| Legacy video | RGB565 (320 × 180, 15 fps, optional matching PCM sidecar) |

File extensions are recognized case-insensitively. The actual container and encoded streams must be supported by the included FFmpeg 7.1 decoder configuration. A recognized extension alone does not guarantee playback. Smaller standard-definition files are a sensible starting point on this device; there is no real-time performance guarantee for all resolutions or codecs.

FFmpeg inputs are bounded to local files of at most 2 GiB minus one byte, up to 32 streams, video dimensions at most 1920 pixels on either side and at most 1920 × 1080 pixels total, and reported duration up to seven days. The RGB565 legacy format is limited to 9,000 frames (10 minutes at 15 fps); its optional same-stem .pcm audio sidecar uses raw 48 kHz stereo PCM. Files outside supported limits or malformed files may be refused or stop with an error. For video, an optional same-stem SRT subtitle file in the same folder can be displayed.

### Player controls

| MPC control | Action |
| --- | --- |
| Turn DATA | Browse the file library. |
| PAD BANK | Next library page, if there are additional pages. |
| Press DATA or PLAY in library | Open selected file, initially paused. |
| PLAY or press DATA during media | Play/pause. |
| STOP during media | Stop and rewind. |
| K1 | Seek proportionally when duration is known. Unknown duration is displayed as --:--, and proportional seeking is unavailable. |
| B1 during video | Toggle subtitles in the standard video mode. |
| B2 during audio | Cycle Waveform, Spectrum, Stereo X/Y and Minimal visualizers. |
| B2 during video | Cycle the three display modes. |
| K2 | Display brightness, restored when leaving the Player. |
| K3 | Preview color skin. |
| Main volume | Playback volume. |
| B3 | Close the media; press again from library to return to Antonio. |

The Player opens on the selected file without starting playback automatically. The application's Play/Pause and STOP controls remain distinct from Antonio's menu-song controls.

When you leave the Player, Antonio restores your selected menu entry, hidden-entry display mode and session skin. The menu song does not automatically restart, and the startup timer remains canceled. To persist a Player skin after reboot, explicitly save it in Antonio's Settings.

The rear power button opens the Player's own NO-first power confirmation. Turn DATA or use + / − to choose, and press DATA to confirm. STOP or B3 cancels. A confirmed YES displays POWERING OFF and requests a shutdown through Antonio.

This is a local media Player, **not** Studio, a recorder, or a trim editor. A previous 14-fixture VM matrix (0.1.1.14 R1) exercised MP3, FLAC, OGG Vorbis, Opus, M4A, AAC, WAV, MP4, MKV, AVI, WebM, MPEG-TS and legacy RGB565 opening and playback. The final 0.1.1.14 R2 Player binary, carried unchanged into 0.1.1.15, passed separate targeted VM tests for MP4 and MPEG-TS seeking/rewinding, audio tail handling and continuous VM PCM output. The entire earlier matrix was not repeated on R2. These are controlled synthetic fixtures, not proof of analog audio fidelity or every possible encoding on physical hardware.

## Recovery

If Antonio never appears or you want the old setup back:

1. Power off the MPC before touching the card.
2. Remove the card and restore your known-good root `autorun.sh` and any selector files you replaced, from the off-card backup. Keep your original mod files and personal media intact.
3. Safely eject and test again; alternatively start the MPC without the mod card to use stock.

An unknown firmware or invalid configuration is rejected before Antonio takes over. A missing target or failed launch causes the dispatcher to fall back to stock when possible. Antonio itself does not install or patch firmware, but the separate mods you launch may behave differently. There is no firmware reinstall step for removing Antonio itself.

## Source and credits

The selector, dispatcher and supporting program code are licensed under GPL-3.0-or-later. Hardware access and pixel glyphs reuse attributed EMUPLER code, and the standalone Player is derived from its Studio/Player code. The selector embeds minimp3 (CC0-1.0); the Player statically links the configured FFmpeg 7.1 components under LGPL-2.1-or-later. The combined application remains GPL-3.0-or-later; other third-party components retain their applicable notices. The complete notices directory accompanies Antonio even when the optional Player is omitted.

See [LICENSE](LICENSE), [PROVENANCE](PROVENANCE.md), [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES.md) and [BUILD_AND_RELINK](BUILD_AND_RELINK.md). The Antonio illustration was generated for OSCILLUNE using OpenAI image generation and is compiled into the selector; its preferred editable artwork and generated include are part of the selector corresponding-source materials. OSCILLUNE makes that embedded illustration, its editable source and generated include available under GPL-3.0-or-later to the extent of its rights. This grant does not assert exclusive statutory copyright or provide a warranty; the rights of recipients to the combined program and corresponding source are not restricted by this README. The separate optional theme recording, “Antonio Holds the Key,” was generated by OSCILLUNE using Gemini and is distributed alongside the software as an installer-authorized aggregate file. No independent standalone reuse grant for that recording is asserted. The viewer's own audio/video content is not part of the distribution.

To build the selector, use Zig 0.17.1 and LLVM strip with `sh build.sh`. The Player uses a separate source-based build and relink recipe, including for a modified FFmpeg library. Obtain the exact corresponding-source archives, matching the binary build, with the build/relink instructions and notices from the same [Releases](https://github.com/OSCILLUNE/atb/releases) download location at no extra charge. The matching source materials are provided with the release, rather than relying on a generic upstream archive.

## Also by OSCILLUNE

- [EMUPLER](https://oscillune.github.io/emupler/) — retro game launcher and media tools for AKAI MPC Sample.
- [HIT SPEED](https://oscillune.github.io/hit-speed/) — original PlayStation homebrew arcade racer.
- [SampleTERM](https://oscillune.github.io/SampleTERM/) — pad-operated shell and SampleCHECK diagnostics.
- [ArpeggiGator](https://oscillune.github.io/ArpeggiGator/) — musical engines for AKAI MPC Sample.
