#!/usr/bin/env python3
"""Import the step-by-step prayer guide data into data/.

The content is already finished in the «Namaz» section of the Islamic Library
project (../islamic-library/assets/data/namaz and
../islamic-library/assets/images/namaz).  This script copies the JSON files
and illustrations into data/ so the Win32 project is self-contained, and
combines the recitation formulas (quotes.json) with the Russian formula names
from ../maktaba/data/namaz/texts.json.

Usage:
    python3 tools/import_data.py [--islamic-library PATH] [--maktaba PATH]
"""
from __future__ import annotations

import argparse
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "data"

PRAYER_KEYS = ["fajr", "dhuhr", "asr", "maghrib", "isha", "vitir"]

# Fallback names for the 19 formulas if ../maktaba is not available.
FORMULA_NAMES = {
    "amin": "Амин",
    "basmala_short": "Басмала (краткая форма)",
    "dua_end": "Завершительное дуа после намаза",
    "jalsa_dua": "Мольба сидя между двумя суджудами (джальса)",
    "qunut": "Кунут (мольба в намазе витр)",
    "rabbana": "Дуа «Раббана» после ташаххуда",
    "ruku_tasbih": "Тасбих поясного поклона (руку)",
    "sajda_tasbih": "Тасбих земного поклона (суджуд)",
    "salam": "Салам (приветствие в завершение намаза)",
    "salawat": "Салават (благословение Пророка)",
    "sana": "Сана (вступительная мольба после такбира)",
    "straightening_call": "Призыв имама при выпрямлении (таки)",
    "straightening_reply": "Ответ молящегося на призыв",
    "taawwudh": "Тааввуз (прибегание к защите Аллаха)",
    "takbir": "Такбир (возвеличивание Аллаха)",
    "tashahhud": "Ташаххуд (полный текст)",
    "tashahhud_1": "Ташаххуд — часть 1",
    "tashahhud_2": "Ташаххуд — часть 2",
    "tashahhud_3": "Ташаххуд — часть 3",
}


def read_json(path: Path):
    return json.loads(path.read_text(encoding="utf-8"))


def write_json(path: Path, value) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        json.dumps(value, ensure_ascii=False, indent=1) + "\n",
        encoding="utf-8",
    )


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--islamic-library", default=str(ROOT.parent / "islamic-library"))
    ap.add_argument("--maktaba", default=str(ROOT.parent / "maktaba"))
    args = ap.parse_args()

    library = Path(args.islamic_library)
    namaz_data = library / "assets" / "data" / "namaz"
    namaz_images = library / "assets" / "images" / "namaz"
    if not namaz_data.is_dir() or not namaz_images.is_dir():
        print(f"Namaz data not found under {library}", file=sys.stderr)
        return 1

    for directory in (DATA / "i18n", DATA / "prayers",
                      DATA / "images" / "education", DATA / "images" / "taharat"):
        directory.mkdir(parents=True, exist_ok=True)

    # Copy JSON sources.
    for name in ("steps.json", "quotes.json", "surahs.json"):
        shutil.copyfile(namaz_data / name, DATA / name)
    shutil.copyfile(namaz_data / "i18n" / "ru.json", DATA / "i18n" / "ru.json")
    for key in PRAYER_KEYS:
        shutil.copyfile(namaz_data / "prayers" / f"{key}.json",
                        DATA / "prayers" / f"{key}.json")

    # Copy illustrations.
    for folder in ("education", "taharat"):
        source = namaz_images / folder
        for file in sorted(source.glob("*.png")):
            shutil.copyfile(file, DATA / "images" / folder / file.name)

    # Formula names: prefer the Maktaba text table when it is available.
    names = dict(FORMULA_NAMES)
    maktaba_texts = Path(args.maktaba) / "data" / "namaz" / "texts.json"
    order: list[str] = []
    if maktaba_texts.is_file():
        for item in read_json(maktaba_texts):
            code = item["code"]
            order.append(code)
            if item.get("name"):
                names[code] = item["name"]

    quotes = read_json(DATA / "quotes.json")
    formulas = []
    seen = set()
    for code in order + [c for c in quotes if c not in order]:
        if code not in quotes or code in seen or code == "takbir_excl":
            continue
        seen.add(code)
        formulas.append({
            "code": code,
            "name": names.get(code, code),
            "text": quotes[code],
        })
    write_json(DATA / "formulas.json", formulas)

    # Sanity checks.
    ru = read_json(DATA / "i18n" / "ru.json")
    assert len(read_json(DATA / "steps.json")) == 15
    assert len(read_json(DATA / "surahs.json")) == 4
    assert len(quotes) == 20
    assert len(formulas) == 19
    assert len(ru["about_namaz"]["sections"]) == 6
    education = sorted((DATA / "images" / "education").glob("*.png"))
    taharat = sorted((DATA / "images" / "taharat").glob("*.png"))
    assert len(education) == 11 and len(taharat) == 8

    print(f"Imported: 6 prayers, 15 step templates, 20 quotes, 4 surahs, "
          f"19 formulas, 6 articles, {len(education)} education images, "
          f"{len(taharat)} taharat images -> {DATA}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
