#!/usr/bin/env python3
"""Pack the guide JSON and illustrations into zlib-compressed resources.

Input:  data/{i18n/*,prayers/*,steps,quotes,surahs,formulas}.json
        data/images/{education,taharat}/*.png
Output: build/gen/guide.json.z, build/gen/img_NN.z,
        build/gen/data.rc, build/gen/data_ids.h, build/gen/pack-summary.json

The PNG decoder is pure Python (zlib + struct) so the packing step also works
inside the build container, which has no Pillow.
"""
from __future__ import annotations

import argparse
import json
import struct
import sys
import time
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "data"
GEN = ROOT / "build" / "gen"

ID_GUIDE_DATA = 3001
IDR_GUIDE_IMAGE_BASE = 3100

PRAYER_KEYS = ["fajr", "dhuhr", "asr", "maghrib", "isha", "vitir"]
IMAGE_MAGIC = b"SGIM"


def read_json(path: Path):
    return json.loads(path.read_text(encoding="utf-8"))


def paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def decode_png(data: bytes) -> tuple[int, int, bytes]:
    """Decode an 8-bit, non-interlaced RGB/RGBA/palette PNG to RGBA bytes."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG file")
    pos = 8
    idat = []
    palette = None
    transparency = None
    width = height = bit_depth = color_type = interlace = None
    while pos + 8 <= len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        chunk_type = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if chunk_type == b"IHDR":
            width, height, bit_depth, color_type, _comp, _filt, interlace = \
                struct.unpack(">IIBBBBB", chunk)
        elif chunk_type == b"PLTE":
            palette = chunk
        elif chunk_type == b"tRNS":
            transparency = chunk
        elif chunk_type == b"IDAT":
            idat.append(chunk)
        elif chunk_type == b"IEND":
            break
    if width is None or height is None:
        raise ValueError("missing IHDR")
    if bit_depth != 8 or interlace != 0:
        raise ValueError(f"unsupported PNG: bit depth {bit_depth}, interlace {interlace}")
    if color_type == 6:
        bpp = 4
    elif color_type == 2:
        bpp = 3
    elif color_type == 3:
        bpp = 1
    else:
        raise ValueError(f"unsupported PNG color type {color_type}")
    raw = zlib.decompress(b"".join(idat))
    stride = width * bpp
    expected = height * (stride + 1)
    if len(raw) != expected:
        raise ValueError(f"unexpected PNG data size {len(raw)} != {expected}")
    rows: list[bytes] = []
    prev = bytearray(stride)
    offset = 0
    for _y in range(height):
        filter_type = raw[offset]
        offset += 1
        line = bytearray(raw[offset:offset + stride])
        offset += stride
        if filter_type == 1:
            for i in range(bpp, stride):
                line[i] = (line[i] + line[i - bpp]) & 0xFF
        elif filter_type == 2:
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 0xFF
        elif filter_type == 3:
            for i in range(stride):
                left = line[i - bpp] if i >= bpp else 0
                line[i] = (line[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif filter_type == 4:
            for i in range(stride):
                left = line[i - bpp] if i >= bpp else 0
                up_left = prev[i - bpp] if i >= bpp else 0
                line[i] = (line[i] + paeth(left, prev[i], up_left)) & 0xFF
        elif filter_type != 0:
            raise ValueError(f"unsupported PNG filter {filter_type}")
        rows.append(bytes(line))
        prev = line

    out = bytearray(width * height * 4)
    if color_type == 6:
        out[:] = b"".join(rows)
    elif color_type == 2:
        trns_rgb = None
        if transparency and len(transparency) >= 6:
            trns_rgb = struct.unpack(">HHH", transparency[:6])
        p = 0
        for row in rows:
            for x in range(0, stride, 3):
                r, g, b = row[x], row[x + 1], row[x + 2]
                a = 255
                if trns_rgb and (r, g, b) == trns_rgb:
                    a = 0
                out[p:p + 4] = bytes((r, g, b, a))
                p += 4
    else:
        if palette is None:
            raise ValueError("palette PNG without PLTE")
        palette_entries = [palette[i:i + 3] for i in range(0, len(palette), 3)]
        alphas = list(transparency) if transparency else []
        p = 0
        for row in rows:
            for idx in row:
                rgb = palette_entries[idx] if idx < len(palette_entries) else b"\0\0\0"
                a = alphas[idx] if idx < len(alphas) else 255
                out[p:p + 4] = rgb + bytes((a,))
                p += 4
    return width, height, bytes(out)


def json_bytes(value) -> bytes:
    return json.dumps(value, ensure_ascii=False, separators=(",", ":")).encode("utf-8")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--quiet", action="store_true")
    args = ap.parse_args()

    i18n_dir = DATA / "i18n"
    locale_files = sorted(i18n_dir.glob("*.json"), key=lambda p: p.stem)
    locales = {path.stem: read_json(path) for path in locale_files}
    if "ru" not in locales:
        print("data/i18n/ru.json is required", file=sys.stderr)
        return 1
    ru = locales["ru"]
    steps = read_json(DATA / "steps.json")
    quotes = read_json(DATA / "quotes.json")
    surahs = read_json(DATA / "surahs.json")
    formulas = read_json(DATA / "formulas.json")
    arabic = read_json(DATA / "arabic.json")
    prayers = {key: read_json(DATA / "prayers" / f"{key}.json") for key in PRAYER_KEYS}

    if len(steps) != 15 or len(surahs) != 4 or len(formulas) != 19 or len(quotes) != 20:
        print("unexpected data counts; run tools/import_data.py first", file=sys.stderr)
        return 1
    if len(arabic.get("quotes", {})) != 20 or len(arabic.get("surahs", {})) != 4:
        print("data/arabic.json must contain 20 quotes and 4 surahs", file=sys.stderr)
        return 1

    GEN.mkdir(parents=True, exist_ok=True)
    rc_lines = ["// Generated by tools/pack_data.py. Do not edit."]

    # Illustrations: sorted by key so resource ids are stable.
    image_dir = DATA / "images"
    image_files = sorted(image_dir.rglob("*.png"),
                         key=lambda p: p.relative_to(image_dir).as_posix())
    images_meta = []
    total_raw = 0
    total_packed = 0
    for index, path in enumerate(image_files):
        key = path.relative_to(image_dir).with_suffix("").as_posix()
        width, height, rgba = decode_png(path.read_bytes())
        if len(rgba) != width * height * 4:
            print(f"{path}: decoded size mismatch", file=sys.stderr)
            return 1
        if not any(rgba[3::4]):
            print(f"{path}: image is fully transparent", file=sys.stderr)
            return 1
        raw = IMAGE_MAGIC + struct.pack("<II", width, height) + rgba
        packed = zlib.compress(raw, 9)
        name = f"img_{index:02d}.z"
        (GEN / name).write_bytes(packed)
        resource_id = IDR_GUIDE_IMAGE_BASE + index
        rc_lines.append(f'{resource_id} RCDATA "build/gen/{name}"')
        images_meta.append({
            "key": key,
            "resource": resource_id,
            "width": width,
            "height": height,
        })
        total_raw += len(raw)
        total_packed += len(packed)

    expected_keys = {
        "education/takbir", "education/qiyom", "education/ruku", "education/sajda",
        "education/jalsa", "education/salam", "education/straight", "education/dua",
        "taharat/step_1", "taharat/step_2", "taharat/step_3",
        "taharat/step_4", "taharat/step_5", "taharat/step_6", "taharat/step_7",
        "taharat/step_8",
    }
    actual_keys = {item["key"] for item in images_meta}
    if actual_keys != expected_keys:
        print(f"image set mismatch: missing {sorted(expected_keys - actual_keys)}, "
              f"extra {sorted(actual_keys - expected_keys)}", file=sys.stderr)
        return 1

    guide = {
        "format": 1,
        "i18n": ru,
        "locales": locales,
        "steps": steps,
        "quotes": quotes,
        "surahs": surahs,
        "formulas": formulas,
        "arabic": arabic,
        "prayers": prayers,
        "images": images_meta,
    }
    guide_raw = json_bytes(guide)
    guide_packed = zlib.compress(guide_raw, 9)
    (GEN / "guide.json.z").write_bytes(guide_packed)
    total_raw += len(guide_raw)
    total_packed += len(guide_packed)
    rc_lines.insert(1, f'{ID_GUIDE_DATA} RCDATA "build/gen/guide.json.z"')
    (GEN / "data.rc").write_text("\n".join(rc_lines) + "\n", encoding="utf-8")

    ids_header = (
        "// Generated by tools/pack_data.py. Do not edit.\n"
        "#pragma once\n"
        f"#define IDR_GUIDE_DATA {ID_GUIDE_DATA}\n"
        f"#define IDR_GUIDE_IMAGE_BASE {IDR_GUIDE_IMAGE_BASE}\n"
    )
    (GEN / "data_ids.h").write_text(ids_header, encoding="utf-8")

    summary = {
        "generated": time.strftime("%Y-%m-%d %H:%M:%S"),
        "prayers": len(prayers),
        "steps": len(steps),
        "quotes": len(quotes),
        "surahs": len(surahs),
        "formulas": len(formulas),
        "images": len(images_meta),
        "guide_raw_bytes": len(guide_raw),
        "guide_packed_bytes": len(guide_packed),
        "total_raw_bytes": total_raw,
        "total_packed_bytes": total_packed,
    }
    (GEN / "pack-summary.json").write_text(
        json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
    if not args.quiet:
        print(json.dumps(summary, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
