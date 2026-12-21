# Third-party components and data attribution

## miniz 3.0.2

Zlib-compatible inflate/deflate library by RAD Game Tools / Valve Software and
Rich Geldreich. Used for decompressing embedded zlib `RCDATA` resources.

- Sources: `src/third_party/miniz/` (`miniz.c`, `miniz_tinfl.c`,
  `miniz_tdef.c` and headers).
- License: MIT — see `src/third_party/miniz/LICENSE`.

## Prayer guide content

The step-by-step prayer guide comes from the finished «Namaz» section of the
Islamic Library project («Исламская библиотека»):

- six prayers (Fajr, Dhuhr, Asr, Maghrib, Isha, Vitr) with resolved step
  templates and recitation texts (`data/prayers/*.json`, `data/steps.json`,
  `data/quotes.json`, `data/surahs.json`);
- ablution (taharat) steps, prayer positions, and the six «About the prayer»
  articles (`data/i18n/ru.json`);
- illustrations of prayer positions and ablution steps
  (`data/images/education/*.png`, `data/images/taharat/*.png`).

The Russian formula names in `data/formulas.json` come from the Maktaba
project's prayer materials (`../maktaba/data/namaz/texts.json`).

The texts, translations, explanations and illustrations belong to their
respective authors and publishers; they are included for offline study with
attribution to the source projects. The GPL-3.0-or-later licence of this
application's code does not relicense those materials.

## Application icon

`src/assets/app-icon.png` is the Kaaba icon from the Namaz project
(`namaz/assets/skins/app-icon.png`, original artwork by Ikhlasulov). It is
trimmed and converted to a multi-resolution Windows icon
(`src/assets/app.ico`) by `tools/make_icon.py`; it is not redrawn or
restyled.

## System components

The application links only Windows system libraries (`COMCTL32`, `GDI32`,
`KERNEL32`, `SHELL32`, `USER32`, `msvcrt`) and uses the system RichEdit
control (`Msftedit.dll` with fallback to `Riched20.dll`). No other
third-party runtime libraries are bundled.
