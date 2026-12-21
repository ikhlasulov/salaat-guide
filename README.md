<p align="center">
  <img src="README/logo.png" alt="Salaat Guide" width="160"/>
</p>

<h1 align="center">Salaat Guide</h1>

<p align="center">
  Step-by-step prayer guide for Windows XP SP3 and later.<br>
  Native Win32 / Common Controls v6 · C++17 · 32-bit · static build.
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="License: GPL v3"/></a>
  <a href="https://www.windows.com/"><img src="https://img.shields.io/badge/Windows-XP%2B-0078D6?logo=windows&amp;logoColor=white" alt="Windows XP+"/></a>
  <a href="https://en.cppreference.com/w/cpp/17"><img src="https://img.shields.io/badge/C%2B%2B-17-00599C?logo=c%2B%2B&amp;logoColor=white" alt="C++17"/></a>
  <a href="https://learn.microsoft.com/windows/win32/api/_winmsg/"><img src="https://img.shields.io/badge/UI-Win32%20%2F%20Common%20Controls-6E6E6E" alt="Win32"/></a>
  <a href="https://github.com/ikhlasulov/salaat-guide/releases"><img src="https://img.shields.io/github/v/release/ikhlasulov/salaat-guide?label=release" alt="Latest release"/></a>
</p>

<p align="center">
  <a href="README.md">English</a> · <a href="README.ru.md">Русский</a>
</p>

## Overview

**Salaat Guide** is a free, native Windows application that teaches how to
perform the Muslim prayer step by step. The finished prayer guide from the
«Namaz» section of the Islamic Library project has been moved to Win32 as a
standalone, fully offline program: six prayers with illustrated step-by-step
lessons, ablution (wudu/taharat), a gallery of prayer positions, six articles
about prayer, recitation formulas and short surahs.

Everything is embedded in the executable as compressed resources; no data
files, network connection, account or telemetry are needed. The interface uses
only standard system controls of the Windows XP–11 era and follows the system
theme, colours and fonts.

<p align="center">
  <img src="README/main.png" alt="Salaat Guide — prayers" width="900"/>
</p>

## Features

- **Six prayers step by step** — Fajr (17 steps), Dhuhr (30), Asr (30),
  Maghrib (24), Isha (30) and Vitr (25) with rak'at labels, recitation texts,
  explanations and illustrations (single, side-by-side and stacked images).
- **Ablution (wudu / taharat)** — all nine steps from intention to washing the
  feet, with illustrations and a progress bar.
- **Prayer positions** — a gallery of nine positions with thumbnails, a large
  illustration and description for the selected position.
- **About the prayer** — six articles (what prayer is, who must pray,
  conditions, etiquette, what invalidates prayer, prayer from a phone) with
  headings, lists, quotes and nested sections rendered in RichEdit.
- **Formulas and short surahs** — 19 recitation formulas (takbir, sana,
  tashahhud, salawat, duas) and the four short surahs in transliteration.
- **Convenient navigation** — `←` / `→` switch steps, `Enter` advances or
  starts a lesson, `Esc` returns to the prayer list, `Ctrl+1`…`Ctrl+6` switch
  sections; the last position and window placement are restored on the next
  launch (can be disabled in `Вид → Открывать последнее место`).
- **Native interface**: menu, text buttons, `SysTabControl32`,
  `SysListView32`, RichEdit, progress bar, status bar and a resource dialog.
  System colours, system font and system theme are used; there is no custom
  drawing, owner-draw controls or HTML/WebView engine. The only icons are the
  application icon and the content illustrations of the guide.
- **Offline and private**: all texts and illustrations are in the executable;
  the application never accesses the network and collects no data.

## Screenshots

| Step-by-step lesson | Two illustrations (Takbir) |
|---|---|
| ![Step](README/step.png) | ![Takbir](README/takbir.png) |

| Stacked illustrations (Jalsa) | Ablution (wudu) |
|---|---|
| ![Jalsa](README/jalsa.png) | ![Wudu](README/wudu.png) |

| Prayer positions | About the prayer |
|---|---|
| ![Positions](README/positions.png) | ![About](README/about.png) |

| Formulas | Short surahs |
|---|---|
| ![Formulas](README/formulas.png) | ![Surahs](README/surahs.png) |

<p align="center">
  <img src="README/finish.png" alt="Lesson finished" width="440"/>
  <img src="README/about-dialog.png" alt="About dialog" width="440"/>
</p>

## Installation

### Installer

Download `SalaatGuide-1.0.0-setup.exe` from
[Releases](https://github.com/ikhlasulov/salaat-guide/releases) and run it.
The standard wizard installs the application for all users:

- on 64-bit Windows — to `C:\Program Files (x86)\Salaat Guide`;
- on 32-bit Windows — to `C:\Program Files\Salaat Guide`.

A Start Menu shortcut is created; a desktop shortcut is optional. The
installation folder contains `SalaatGuide.exe`, `LICENSE`, `THIRD_PARTY.md`
and the standard uninstaller (`unins000.exe` / `unins000.dat`).

### Portable archive

Download `SalaatGuide-1.0.0-win32.zip` from
[Releases](https://github.com/ikhlasulov/salaat-guide/releases), extract it to
any folder and run `SalaatGuide.exe`:

```text
SalaatGuide-1.0.0-win32\
  SalaatGuide.exe
  LICENSE
  THIRD_PARTY.md
```

The executable is statically linked with the MinGW runtime and needs no
additional runtime libraries on Windows XP or later (32-bit and 64-bit
Windows).

Settings are stored in `%APPDATA%\SalaatGuide\settings.json`. Override the
folder with the `SALAAT_GUIDE_DATA_DIR` environment variable for portable or
test runs.

## Keyboard shortcuts

| Key | Action |
|---|---|
| `←` / `→` | Previous / next step in a prayer lesson or ablution |
| `Enter` | Start the selected prayer; next step / finish / done in the step player; open a prayer in the list |
| `Esc` | Back to the prayer list from a lesson |
| `F1` | About the program |
| `Ctrl+1` … `Ctrl+6` | Switch sections: Намаз, Омовение, Позы намаза, О намазе, Формулы, Короткие суры |
| `Tab` / `Shift+Tab` | Move focus between controls |
| Double-click | Open the selected prayer lesson |

## Building from source

Requirements: MinGW-w64 (`i686-w64-mingw32-g++`, `i686-w64-mingw32-gcc`,
`i686-w64-mingw32-windres`), GNU Make and Python 3 (standard library only)
for packing resources. The data is already present in `data/`.

```bash
git clone https://github.com/ikhlasulov/salaat-guide.git
cd salaat-guide
./build.sh
```

`build.sh` produces:

```text
dist/SalaatGuide.exe    — 32-bit GUI application
build/test_guide.exe    — core test runner
```

The installer is built with Inno Setup 5.5.9 Unicode (Windows XP+ compatible)
from `installer/SalaatGuide.iss`:

```text
ISCC.exe installer\SalaatGuide.iss
```

It produces `dist/SalaatGuide-1.0.0-setup.exe`.

## Testing

```bash
make test
(cd build && wine test_guide.exe)
./test-wine.sh
```

Expected result: `5276 passed, 0 failed`. `./test-wine.sh` runs the same tests
under Wine and launches the application in Wine/Xvfb, writing screenshots to
`tests/out/` (`app.png`, `step.png`, `step2.png`, `jalsa.png`, `wudu.png`,
`positions.png`, `about.png`, `formulas.png`, `surahs.png`, `finish.png`,
`about_dialog.png`).

## Data

- `%APPDATA%\SalaatGuide\settings.json` — window placement, active section,
  last prayer/step, last ablution step and the “open last position” option.
- `SALAAT_GUIDE_DATA_DIR` — optional override for portable or test runs.
- Files are written atomically: a temporary file, `FlushFileBuffers`, then
  `MoveFileEx(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.

The guide texts and illustrations are embedded in the executable as
zlib-compressed `RCDATA` resources; the application never modifies them.

`data/` contains the imported source materials in readable form (JSON and
PNG). They can be regenerated from the sibling projects with
`python3 tools/import_data.py` and packed with `python3 tools/pack_data.py`.

## Project structure

```text
src/
  main.cpp           entry point, single-instance mutex, accelerators
  mainwindow.*       Win32 main window, tabs, step players, lists, navigation
  dialogs.*          resource dialogs (About)
  render.*           RichEdit document builders and formatting helpers
  guide.*            embedded guide data, step resolution, illustrations
  images.*           illustration scaling and alpha compositing
  settings.*         settings.json
  json.*             minimal JSON parser/serializer
  util.*             UTF-8/UTF-16, paths, atomic file writing
  resource.h, app.rc, app.manifest, assets/
  third_party/miniz/ zlib-compatible decompressor
data/                guide JSON sources and illustrations
build/gen/           generated resource ids and compressed resources
tests/               test_guide.cpp
installer/           Inno Setup script for the Windows installer
README/              logo and interface screenshots
tools/               import_data.py, pack_data.py, make_icon.py
```

## Credits

- **Guide content and illustrations**: the finished «Namaz» section of the
  Islamic Library project (prayers, step templates, quotes, surahs, taharat,
  positions and articles). Formula names come from Maktaba. The texts and
  illustrations belong to their respective authors and publishers.
- **Compression**: [miniz](https://github.com/richgel999/miniz) 3.0.2 (MIT).
- **Application icon**: Kaaba artwork from the Namaz project
  (`src/assets/app-icon.png`), converted to a Windows icon without redrawing.
- **Interface**: Windows system controls, system fonts and the system theme.

See [THIRD_PARTY.md](THIRD_PARTY.md) for details.

## License

Copyright (C) 2026 Ikhlasulov.

Salaat Guide is free software: you can redistribute it and/or modify it under
the terms of the **GNU General Public License, version 3 or later**. See
[LICENSE](LICENSE) for the full text. Third-party components and data are
described in [THIRD_PARTY.md](THIRD_PARTY.md).

## Author

**Ikhlasulov** — [github.com/ikhlasulov](https://github.com/ikhlasulov)

Bug reports and contributions are welcome.
