"""Arrange unmodified native snapshots by device family for side-by-side review."""

import argparse
import json
import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageOps

ROOT = Path(__file__).resolve().parents[2]
HARDWARE = json.loads((ROOT / "assets/hardware/manifest.json").read_text())["hardware"]


def check_enclosures(pedals):
    """Check the visible silhouette separately from transparent space reserved for cables."""
    layers = ROOT / "assets/hardware/studio/layers"
    files = {entry[key] for entry in pedals for key in ("panel", "thumbnail")}
    for name in sorted(files):
        with Image.open(layers / name) as image:
            alpha = image.getchannel("A")
        # Half opacity locates the solid edge. Allow antialiasing, but reject detached pixels.
        bounds = alpha.point([0] * 128 + [255] * 128).getbbox()
        if not bounds or max(abs(a - b) for a, b in zip(bounds, alpha.getbbox())) > 4:
            raise ValueError(f"Missing body or stray edge pixels in {name}")
        x, y, right, bottom = bounds
        width, height = right - x, bottom - y
        if width >= 0.82 * height:
            raise ValueError(f"Expected a portrait enclosure in {name}")
        # Exclude the bevel and rounded corners when checking for holes in the face.
        dx, dy = int(0.08 * width), int(0.10 * height)
        if alpha.crop((x + dx, y + dy, right - dx, bottom - dy)).getextrema()[0] < 245:
            raise ValueError(f"Unexpected face transparency in {name}")
    print(f"Checked {len(files)} case and thumbnail silhouettes")


def sheet(folder, entries, kind, columns, name, cell):
    """Preserve the complete panel, including off-centre EQ and response layouts."""
    w, h = cell
    output = Image.new("RGB", (w * columns, (h + 25) * math.ceil(len(entries) / columns)), "#1d1b1a")
    draw = ImageDraw.Draw(output)
    try:
        font = ImageFont.truetype("DejaVuSans.ttf", 13)
    except OSError:
        font = ImageFont.load_default()
    for i, entry in enumerate(entries):
        key = entry["id"]
        source = Image.open(folder / f"{key}-{kind}.png").convert("RGB")
        if kind in ("stage", "compact") and entry["category"] == "pedal":
            scale = 1 if kind == "stage" else 2
            source = source.crop((0, 38 * scale, source.width, source.height))
            if key not in {
                "equalizer",
                "graphic_eq",
                "ten_band_eq",
                "high_pass",
                "low_pass",
                "wah",
                "auto_wah",
                "envelope_filter",
                "acoustic_simulator",
                "resonant_filter",
                "tone_stack_eq",
            }:
                margin = max(0, int((source.width - source.height * entry["width"] / entry["height"]) / 2) - 3)
                source = source.crop((margin, 0, source.width - margin, source.height))
        a = ImageOps.contain(source, (w - 3, h - 3), Image.Resampling.LANCZOS)
        x, y = i % columns * w, i // columns * (h + 25)
        output.paste(a, (x + (w - a.width) // 2, y + (h - a.height) // 2))
        draw.text((x + 6, y + h + 4), entry["title"], font=font, fill="#eee5d7")
    output.save(folder.parent / (name + ".png"))


def comparison(folder):
    """Match bypass state to the baseline if the original panel was disabled."""
    baseline = folder.parent / "before"
    if not baseline.exists():
        return
    rows = [
        "gate",
        "drive",
        "redvale_drive_two",
        "reverse_delay",
        "compressor",
        "plate_reverb",
        "ten_band_eq",
        "amp",
    ]
    table = Image.new("RGB", (1800, len(rows) * 484), "#151515")
    for row, key in enumerate(rows):
        previous = Image.open(baseline / (key + "-stage.png"))
        suffix = "-stage.png" if key in ("drive", "amp") else "-bypass.png"
        table.paste(previous, (0, row * 484))
        table.paste(Image.open(folder / (key + suffix)), (900, row * 484))
    table.save(folder.parent / "before-after.png")


def main(folder):
    pedals = [e for e in HARDWARE if e["category"] == "pedal"]
    check_enclosures(pedals)
    comparison(folder)
    other = [e for e in HARDWARE if e["category"] in ("amplifier", "cabinet")]
    for kind in ("stage", "compact"):
        sheet(folder, pedals, kind, 7, "pedals-" + kind, (420, 302))
        sheet(folder, other, kind, 4, "rigs-" + kind, (427, 227))
    for kind in ("gear", "chain", "gear2", "chain2"):
        sheet(folder, pedals + other, kind, 10, "review-" + kind, (224, 152))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    main(parser.parse_args().folder)
