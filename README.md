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
lessons, ablution (wudu/taharat), a gallery of prayer positions with the
original inNamaz illustrations, six articles about prayer, recitation formulas
and short surahs with verified Arabic originals and transliteration.

Everything is embedded in the executable as compressed resources; no data
files, network connection, account or telemetry are needed. The interface uses
only standard system controls of the Windows XP–7 era (menu, navigation tree,
lists, RichEdit, progress bar, standard buttons) on the dialog face colour and
follows the system theme, colours and fonts.

<p align="center">
  <img src="README/screenshot-main.png" alt="Salaat Guide — prayers" width="900"/>
</p>

## Features

- **Compact navigation tree** — the tree on the left lists only content
  sections: `Намаз` with the six prayers, ablution, positions, `О намазе`
  with six articles, formulas and short surahs (lesson steps are not tree
  nodes). The overview shows a prayer list, description and “Открыть урок”;
  lessons are pages with a progress bar and local “Назад / Начать сначала”
  and “Далее / Завершить / Готово” buttons. There is no toolbar or status bar.
- **Six prayers step by step** — Fajr (17 steps), Dhuhr (30), Asr (30),
  Maghrib (24), Isha (30) and Vitr (25) with rak'at labels, verified Arabic
  originals, transliteration, explanations and original illustrations.
- **No scrolling in prayer lessons** — the step text is fitted automatically
  (fonts and spacing shrink to fit) and has no scrollbar, so nothing has to
  be scrolled during prayer.
- **Arabic and transliteration layers** — verified Arabic texts with
  diacritics (Quran.com imlaei text, Sunnah.com hadith pages, Hisn al-Muslim)
  and transliteration can be toggled independently in `Вид`; at least one
  layer always stays on.
- **Optional explanations** — step explanations can be turned off in
  `Вид → Показывать пояснения`; recitation formulas and quotes stay visible,
  leaving only what is pronounced in the prayer.
- **Ablution (wudu / taharat)** — all nine steps from intention to washing the
  feet, with illustrations and a progress bar.
- **Prayer positions** — a gallery of eight positions with the original
  inNamaz illustrations (takbir, qiyom, ruku, sajda, jalsa, salam, straight,
  dua), thumbnails, a large preview and description.
- **About the prayer** — six articles (what prayer is, who must pray,
  conditions, etiquette, what invalidates prayer, prayer from a phone) with
  headings, lists, quotes and nested sections rendered in RichEdit.
- **Formulas and short surahs** — 19 recitation formulas (takbir, sana,
  tashahhud, salawat, duas) and the four short surahs in Arabic and
  transliteration.
- **Convenient navigation** — `←` / `→` switch steps, `Enter` advances or
  starts a lesson, `Esc` returns to the previous level, `Ctrl+1`…`Ctrl+6`
  switch sections; the last position and window placement are restored on the
  next launch (can be disabled in `Вид → Открывать последнее место`).
- **Native interface**: menu, `SysTreeView32` on the left, grey content
  area, `SysListView32`, RichEdit, progress bar, standard buttons and a
  resource dialog. System colours, system font (`lfMessageFont` and its bold
  variant) and system theme are used; there is no custom drawing, no
  owner-draw controls, no white page panels and no HTML/WebView engine. The
  only icons are the application icon and the content illustrations.
- **Offline and private**: all texts and illustrations are in the executable;
  the application never accesses the network and collects no data.


## Installation

### Installer

Download `SalaatGuide-1.0.18-setup.exe` from
[Releases](https://github.com/ikhlasulov/salaat-guide/releases) and run it.
The standard wizard installs the application for all users:

- on 64-bit Windows — to `C:\Program Files (x86)\Salaat Guide`;
- on 32-bit Windows — to `C:\Program Files\Salaat Guide`.

A Start Menu shortcut is created; a desktop shortcut is optional. The
installation folder contains `SalaatGuide.exe`, `LICENSE`, `THIRD_PARTY.md`
and the standard uninstaller (`unins000.exe` / `unins000.dat`).

### Portable archive

Download `SalaatGuide-1.0.18-win32.zip` from
[Releases](https://github.com/ikhlasulov/salaat-guide/releases), extract it to
any folder and run `SalaatGuide.exe`:

```text
SalaatGuide-1.0.18-win32\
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
| `←` / `→` | Previous / next step in a prayer lesson or ablution (when focus is outside the navigation tree) |
| `Enter` | Start the selected prayer/article; next step / finish / done in the step player |
| `Esc` | Back to the prayer list / article list |
| `F1` | About the program |
| `Ctrl+1` … `Ctrl+6` | Switch sections: Намаз, Омовение, Позы намаза, О намазе, Формулы, Короткие суры |
| `Вид → Показывать арабский` / `Показывать транслитерацию` | Toggle the Arabic original and/or transliteration layers |
| `Вид → Показывать пояснения` | Toggle explanations in prayer and ablution steps |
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

It produces `dist/SalaatGuide-1.0.18-setup.exe`.

## Testing

```bash
make test
(cd build && wine test_guide.exe)
./test-wine.sh
```

Expected result: `6785 passed, 0 failed`. `./test-wine.sh` runs the same tests
under Wine and launches the application in Wine/Xvfb (with the classic Wine
appearance: winecfg → Desktop Integration → No Theme), writing screenshots to
`tests/out/` (`app.png`, `step.png`, `step2.png`, `step3.png`, `jalsa.png`,
`salam.png`, `wudu.png`, `wudu2.png`, `positions.png`, `about.png`,
`article.png`, `formulas.png`, `surahs.png`, `finish.png`,
`about_dialog.png`).

## Data

- `%APPDATA%\SalaatGuide\settings.json` — window placement, active section,
  last prayer/step, last ablution step, Arabic/transliteration layers,
  explanations visibility and the “open last position” option.
- `SALAAT_GUIDE_DATA_DIR` — optional override for portable or test runs.
- Files are written atomically: a temporary file, `FlushFileBuffers`, then
  `MoveFileEx(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.

The guide texts and illustrations are embedded in the executable as
zlib-compressed `RCDATA` resources; the application never modifies them.

`data/` contains the source materials in readable form: JSON and PNG from the
Islamic Library / inNamaz projects, plus `data/arabic.json` with verified
Arabic originals and their source references. `python3 tools/import_data.py`
re-imports the base JSON/images from the sibling projects, and
`python3 tools/pack_data.py` packs everything into the executable.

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
README/              logo and interface screenshot
tools/               import_data.py, pack_data.py, make_icon.py
```

## Credits

- **Guide content**: the finished «Namaz» section of the Islamic Library
  project (prayers, step templates, quotes, surahs, taharat, positions and
  articles). Formula names come from Maktaba.
- **Pose illustrations**: original assets of the inNamaz Android application
  (XAPK 13.0.0, `assets/flutter_assets/assets/education/`).
- **Arabic originals**: Quran.com API (`imlaei` text), Sunnah.com hadith pages
  (Sahih al-Bukhari, Sunan Abi Dawud, Sunan an-Nasa'i, Sahih Muslim) and Hisn
  al-Muslim on Sunnah.com; references are listed in `data/arabic.json`.
- **Compression**: [miniz](https://github.com/richgel999/miniz) 3.0.2 (MIT).
- **Application icon**: based on the [Tango icon theme](https://commons.wikimedia.org/wiki/Tango_icons) (Tango Desktop
  Project, `src/assets/app-icon.png`), converted to a Windows icon without
  redrawing.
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
