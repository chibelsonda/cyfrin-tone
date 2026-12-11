"""Check Cyfrin Tone hardware files and the panel coordinates used by the native UI."""
import json
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "assets" / "hardware"


def check_png(filename, size=None):
    assert filename == Path(filename).name and filename.endswith(".png"), filename
    with (ASSETS / filename).open("rb") as image:
        header = image.read(33)
    assert header[:16] == b"\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR", filename
    width, height = struct.unpack(">II", header[16:24])
    assert 1 <= width <= 4096 and 1 <= height <= 4096, filename
    assert header[25] == 6, f"{filename} must include RGBA"
    if size is not None:
        assert (width, height) == size, filename


def check_anchor(anchor):
    assert 0 < anchor["x"] < 1 and 0 < anchor["y"] < 1, anchor
    assert 0 < anchor["diameter"] < 0.3, anchor


def main():
    presets = (ROOT / "src" / "core" / "parameters" / "Preset.cpp").read_text()
    parameter_ids = set(re.findall(r'\{\s*"([a-z][a-z_]+)"\s*,\s*"[^"]+"\s*,\s*"', presets))
    manifest = json.loads((ASSETS / "manifest.json").read_text())
    assert manifest["version"] == 2
    expected = {"amp", "cabinet", "gate", "compressor", "drive", "equalizer", "delay", "reverb",
                "chorus", "flanger", "phaser", "tremolo", "harmonic_tremolo", "vibrato", "rotary", "vibe",
                "auto_pan", "bucket_brigade", "tape_echo", "ping_pong", "knob", "microphone"}
    included = {entry["id"] for entry in manifest["hardware"]}
    assert included == expected and len(manifest["hardware"]) == len(expected)
    count = 0
    for item in manifest["hardware"]:
        size = (item["width"], item["height"])
        check_png(item["image"], size)
        if item["category"] in ("amplifier", "pedal"):
            check_png(f'{item["id"]}_thumb.png')
        if "panel" not in item:
            continue
        check_png(item["panel"], size)
        seen = set()
        for control in item["controls"]:
            assert control["type"] == "rotary"
            assert control["parameter"] in parameter_ids and control["parameter"] not in seen
            assert control["label"]
            seen.add(control["parameter"])
            check_png(control["sprite"], (256, 256))
            check_anchor(control)
            count += 1
        if "switch" in item:
            assert item["switch"]["parameter"] in parameter_ids
            check_anchor(item["switch"])
        check_anchor(item["indicator"])
    print(f"{len(included)} hardware entries and {count} rotary control anchors verified")


if __name__ == "__main__":
    main()
