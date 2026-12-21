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
- images of ablution steps (`data/images/taharat/*.png`);
- prayer position illustrations (`data/images/education/*.png`) are the
  original assets of the inNamaz Android application (version 11.0.9, XAPK
  `inNamaz+-+обучение+намазу_11.0.9_APKPure.xapk`, folder
  `assets/flutter_assets/assets/education/`: takbir, qiyom, ruku, sajda,
  jalsa, salam, straight, dua).

The Arabic originals with diacritics in `data/arabic.json` were taken from
verified online editions: the Quran.com API (`imlaei` text), Sunnah.com hadith
pages (Sahih al-Bukhari 780, 3370, 6115, 6265; Sunan Abi Dawud 874, 997;
Sunan an-Nasa'i 900, 1133; Sahih Muslim 591) and Hisn al-Muslim 66, 118 on
Sunnah.com. The exact references are listed in the `sources` field of that
file. Where the earlier transliteration differed from the chosen Arabic text
(the Witr qunut), the transliteration was corrected to match the Arabic
source.

The Russian formula names in `data/formulas.json` come from the Maktaba
project's prayer materials (`../maktaba/data/namaz/texts.json`).

The texts, translations, explanations and illustrations belong to their
respective authors and publishers; they are included for offline study with
attribution to the source projects. The GPL-3.0-or-later licence of this
application's code does not relicense those materials.

## Application icon

`src/assets/app-icon.png` is the application icon based on the
[Tango icon theme](https://commons.wikimedia.org/wiki/Tango_icons) (Tango
Desktop Project). It is trimmed and converted to a multi-resolution Windows
icon (`src/assets/app.ico`) by `tools/make_icon.py`; it is not redrawn or
restyled.

## System components

The application links only Windows system libraries (`COMCTL32`, `GDI32`,
`KERNEL32`, `SHELL32`, `USER32`, `msvcrt`) and uses the system RichEdit
control (`Msftedit.dll` with fallback to `Riched20.dll`). No other
third-party runtime libraries are bundled.
