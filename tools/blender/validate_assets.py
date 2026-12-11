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
    parameter_ids = set(re.findall(r'\{\s*"([a-z][a-z0-9_]+)"\s*,\s*"[^"]+"\s*,\s*"', presets))
    manifest = json.loads((ASSETS / "manifest.json").read_text())
    assert manifest["version"] == 2
    expected = {"amp", "harbor_amp", "sterling_amp", "fieldnote_amp", "ironwake_amp", "crownline_amp", "rookwell_amp", "northwick_amp", "loxley_amp", "knob_brass", "amp_toggle_on", "amp_toggle_off", "cabinet", "gate", "compressor", "drive", "equalizer", "delay", "reverb",
                "chorus", "flanger", "phaser", "tremolo", "harmonic_tremolo", "vibrato", "rotary", "vibe",
                "auto_pan", "bucket_brigade", "tape_echo", "ping_pong", "reverse_delay", "multi_tap", "ducking_delay",
                "modulated_delay", "shimmer_delay", "room_reverb", "plate_reverb", "spring_reverb", "chamber_reverb",
                "cathedral_reverb", "ambient_reverb", "shimmer_reverb", "reverse_reverb", "convolution_reverb",
                "graphic_eq", "ten_band_eq", "high_pass", "low_pass", "wah", "auto_wah", "envelope_filter", "resonant_filter", "acoustic_simulator", "knob", "microphone"}
    included = {entry["id"] for entry in manifest["hardware"]}
    assert included == expected and len(manifest["hardware"]) == len(expected)
    rotary = faders = treadles = toggles = 0
    for item in manifest["hardware"]:
        size = (item["width"], item["height"])
        check_png(item["image"], size)
        if item["category"] in ("amplifier", "pedal"):
            check_png(f'{item["id"]}_thumb.png')
        if "panel" not in item:
            continue
        check_png(item["panel"], size)
        if "powered_panel" in item:
            check_png(item["powered_panel"], size)
        if item["category"] == "amplifier":
            rows = {control["y"] for control in item["controls"] if control["parameter"] != "amp_on"}
            switches = {control["parameter"] for control in item["controls"] if control["type"] == "toggle"}
            assert "amp_on" in switches
            if item["id"] == "sterling_amp":
                assert "amp_bright" in switches
            if item["id"] == "ironwake_amp":
                assert "amp_tight" in switches
            if item["id"] == "crownline_amp":
                assert "amp_chime" in switches
            if item["id"] == "rookwell_amp":
                assert "amp_boost" in switches
            if item["id"] == "northwick_amp":
                assert "amp_lead" in switches
            if item["id"] == "loxley_amp":
                assert "amp_cascade" in switches and "powered_panel" in item
            assert 1 <= len(rows) <= 2, f'{item["id"]} must have one or two horizontal control rows'
        seen = set()
        for control in item["controls"]:
            assert control["parameter"] in parameter_ids and control["parameter"] not in seen
            assert control["label"]
            seen.add(control["parameter"])
            check_anchor(control)
            if control["type"] == "rotary":
                check_png(control["sprite"], (256, 256))
                rotary += 1
            elif control["type"] == "toggle":
                toggles += 1
            elif control["type"] == "treadle":
                height = control["height"]
                width = control["diameter"]
                assert 0 < height < 2 * min(control["y"], 1 - control["y"]), control
                assert width < 2 * min(control["x"], 1 - control["x"]), control
                check_png(control["sprite"])
                treadles += 1
            else:
                assert control["type"] == "vertical_fader"
                travel = control["travel"]
                assert 0 < travel < 2 * min(control["y"], 1 - control["y"]), control
                faders += 1
        if "switch" in item:
            assert item["switch"]["parameter"] in parameter_ids
            check_anchor(item["switch"])
        check_anchor(item["indicator"])
    print(f"{len(included)} hardware entries, {rotary} rotary controls, {faders} faders, {treadles} treadle, and {toggles} toggles verified")


if __name__ == "__main__":
    main()
