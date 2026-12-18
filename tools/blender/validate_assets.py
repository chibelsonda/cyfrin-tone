"""Check Cyfrin Tone hardware files and the panel coordinates used by the native UI."""
import json
import math
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "assets" / "hardware"


def check_png(filename, size=None):
    assert filename == Path(filename).name and filename.endswith(".png"), filename
    path = ASSETS / filename
    if filename == "walnut.png":
        path = ASSETS / "studio" / "masters" / filename
    elif filename.startswith(("case_", "tile_", "dial_", "mount_", "plug_", "washer_")):
        path = ASSETS / "studio" / "layers" / filename
    with path.open("rb") as image:
        header = image.read(33)
    assert header[:16] == b"\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR", filename
    width, height = struct.unpack(">II", header[16:24])
    assert 1 <= width <= 4096 and 1 <= height <= 4096, filename
    if filename in ("walnut.png", "cabinet_floor.png"):
        assert header[25] == 2 and width > 2 * height, f"Expected a wide RGB background in {filename}"
    else:
        assert header[25] == 6, f"{filename} must include RGBA"
    if size is not None:
        assert (width, height) == size, filename


def check_anchor(anchor, maximum=0.3):
    assert 0 < anchor["x"] < 1 and 0 < anchor["y"] < 1, anchor
    assert 0 < anchor["diameter"] < maximum, anchor


def main():
    presets = (ROOT / "src" / "core" / "parameters" / "Preset.cpp").read_text()
    # Use the portable parameter table so stale artwork bindings fail without launching Blender or JUCE.
    parameter_ids = set(re.findall(r'\{\s*"([a-z][a-z0-9_]+)"\s*,\s*"[^"]+"\s*,\s*"', presets))
    manifest = json.loads((ASSETS / "manifest.json").read_text())
    assert manifest["version"] == 2
    expected = {"amp", "harbor_amp", "sterling_amp", "fieldnote_amp", "ironwake_amp", "crownline_amp",
                "rookwell_amp", "northwick_amp", "loxley_amp", "juniper_amp", "orison_amp", "strata_amp", "marlow_amp",
                "alder_preamp", "trestle_amp", "redvale_amp", "redvale_cabinet",
                "amp_toggle_on", "amp_toggle_off", "cabinet", "bedrock_cabinet", "bramble_cabinet",
                "anvil_cabinet", "windrow_cabinet", "kindling_cabinet", "lark_cabinet", "crossbeam_cabinet",
                "gate", "compressor", "coil_d1_crossbeam", "coil_d1_on_axis_crossbeam", "coil_d1_25cm_crossbeam",
                "coil_d1_25cm_edge_crossbeam", "weft_r1_crossbeam", "folio_c1_crossbeam", "room_41_crossbeam",
                "drive", "equalizer", "delay", "reverb",
                "chorus", "flanger", "phaser", "tremolo", "harmonic_tremolo", "vibrato", "rotary", "vibe",
                "auto_pan", "bucket_brigade", "tape_echo", "ping_pong", "reverse_delay", "multi_tap", "ducking_delay",
                "modulated_delay", "shimmer_delay", "room_reverb", "plate_reverb", "spring_reverb", "chamber_reverb",
                "cathedral_reverb", "ambient_reverb", "shimmer_reverb", "reverse_reverb", "convolution_reverb",
                "graphic_eq", "ten_band_eq", "high_pass", "low_pass", "wah", "auto_wah", "envelope_filter", "resonant_filter",
                "acoustic_simulator", "transparent_overdrive", "blues_overdrive", "mid_boost_overdrive", "british_distortion",
                "hard_clip_distortion", "modern_distortion", "metal_distortion", "silicon_fuzz", "germanium_fuzz",
                "octave_fuzz", "tube_saturation", "tape_saturation", "clean_crunch", "optical_compressor", "fet_compressor",
                "guitar_sustainer", "noise_suppressor", "volume_pedal", "expander", "limiter", "clean_boost", "analog_chorus",
                "dimension_chorus", "through_zero_flanger", "multi_stage_phaser", "digital_delay", "tone_stack_eq",
                "octaver", "pitch_shifter", "detune", "harmonizer", "expression_pitch", "polyphonic_pitch",
                "freeze", "swell", "feedback_simulator", "guitar_synth", "stereo_width", "phase_inverter",
                "stereo_balance", "knob", "standard_gate", "hard_gate", "soft_gate",
                "adaptive_gate", "studio_gate", "keyed_gate", "spectral_suppressor",
                "redvale_drive_one", "redvale_drive_two", "redvale_chorus"}
    included = {entry["id"] for entry in manifest["hardware"]}
    # Check the live catalog separately so omissions in this validator cannot hide missing panels.
    catalog = (ROOT / "src/ui/hardware/StudioDevices.h").read_text()
    devices = set(re.findall(r'Effect::\w+,\s*DeviceCategory::\w+,\s*"([^"]+)"', catalog))
    assert devices and not devices - included, f"Gear without artwork: {sorted(devices - included)}"
    assert included == expected and len(manifest["hardware"]) == len(expected)
    assets = {entry["id"]: entry for entry in manifest["hardware"]}
    coil_positions = {}
    amp_voicing_switches = {
        "sterling_amp": "amp_bright",
        "ironwake_amp": "amp_tight",
        "crownline_amp": "amp_chime",
        "rookwell_amp": "amp_boost",
        "northwick_amp": "amp_lead",
        "loxley_amp": "amp_cascade",
        "juniper_amp": "amp_fat",
        "orison_amp": "amp_silk",
        "strata_amp": "amp_contour",
        "marlow_amp": "amp_pad",
        "alder_preamp": "amp_notch",
        "trestle_amp": "amp_deep",
    }
    check_png("washer_jack.png", (96, 144))
    check_png("walnut.png")
    check_png("cabinet_floor.png")
    check_png("amp_rack.png", (2060, 763))
    for part in ("seat", "button", "lens"):
        check_png(f"mount_top_{part}.png", (192, 192))
    dials = manifest["studio"]["dials"]
    assert len(dials) >= 12 and all(pivot["cap_y"] == 0.5 for pivot in dials.values())
    used = set()
    for layer in ("tread", "track", "fader", "lever_up", "lever_down"):
        check_png(f"mount_{layer}.png")
    rotary = faders = treadles = toggles = 0
    for item in manifest["hardware"]:
        size = (item["width"], item["height"])
        check_png(item["image"], size)
        if "overlayFor" in item:
            cabinet = assets[item["overlayFor"]]
            if cabinet.get("source") == "imagegen":
                assert math.isclose(size[0] / size[1], cabinet["width"] / cabinet["height"], rel_tol=0.005), item
            else:
                assert size == (cabinet["width"], cabinet["height"]), item
            check_anchor(item["capsule"])
        if item["id"].startswith("coil_d1_"):
            assert item["overlayFor"] == "crossbeam_cabinet", item
            coil_positions[item["id"]] = item["capsule"]
        if item["category"] == "pedal":
            key = item["id"]
            housing = item["housing"]
            assert item["panel"] == item["image"] == f"case_{housing}.png", key
            assert item["thumbnail"] == f"tile_{housing}.png", key
            assert item["face_width"] * size[0] < 0.88 * size[1], key
            face = item["face_width"]
            assert 0 < face < 1
            check_png(item["thumbnail"], (round(224 * 0.44 / (1 - face)), 224))
            assert len(item["jacks"]) == 2
            for jack in item["jacks"]:
                check_png(jack["sprite"])
                assert 0 < jack["x"] < 1 and 0 < jack["y"] < 1
            knobs = [c for c in item["controls"] if c["type"] == "rotary"]
            assert len({(c["sprite"], c["diameter"]) for c in knobs}) <= 1, key
            assert all(c["diameter"] <= face * 0.28 + 1e-6 for c in knobs), key
            anchors = item["controls"] + [item["indicator"], item["switch"]]
            for i, anchor in enumerate(anchors):
                for other in anchors[:i]:
                    dx = abs(anchor["x"] - other["x"])
                    dy = abs(anchor["y"] - other["y"]) * size[1] / size[0]
                    if "treadle" not in (anchor.get("type"), other.get("type")):
                        assert math.hypot(dx, dy) >= (anchor["diameter"] + other["diameter"]) / 2 - 0.001, key
        if "photo_crop" in item:
            left, top, right, bottom = item["photo_crop"]
            assert item["category"] == "pedal" and item.get("source") == "imagegen", item
            assert 0 <= left < right <= 1 and 0 <= top < bottom <= 1, item
            if "photo_shell" in item:
                assert item["photo_shell"] == item["panel"] == item["image"], item
        elif item["category"] == "pedal":
            check_png(item.get("thumbnail", f'{item["id"]}_thumb.png'))
        if "panel" not in item:
            continue
        check_png(item["panel"], tuple(item.get("panel_size", size)))
        if "powered_panel" in item:
            check_png(item["powered_panel"], tuple(item.get("powered_size", size)))
        if "input_connection" in item:
            assert item["category"] == "amplifier", item
            check_anchor(item["input_legend"])
            connection = item["input_connection"]
            check_png(connection["sprite"])
            assert 0 < connection["width"] < 0.3, connection
            assert all(0 < connection[key] < 1 for key in ("plugX", "plugY")), connection
        if "toggle_collar" in item:
            check_png(item["toggle_collar"], (256, 256))
        if item.get("numbered_dials"):
            assert item["category"] == "amplifier" and item.get("draw_legends"), item
        if item["category"] == "amplifier":
            assert item["image"] == item["panel"], item["id"]
            rows = {control["y"] for control in item["controls"] if control["type"] == "rotary"}
            switches = {control["parameter"] for control in item["controls"] if control["type"] == "toggle"}
            assert "amp_on" in switches
            voicing_switch = amp_voicing_switches.get(item["id"])
            if voicing_switch:
                assert voicing_switch in switches, f'{item["id"]} is missing the {voicing_switch} toggle'
            if item["id"] == "loxley_amp":
                assert "powered_panel" in item
            assert 1 <= len(rows) <= 2, f'{item["id"]} must have one or two horizontal rotary rows'
        seen = set()
        for control in item["controls"]:
            assert control["parameter"] in parameter_ids and control["parameter"] not in seen
            assert control["label"]
            if item.get("draw_legends"):
                assert 0 < control["legendY"] < 1, control
            if "options" in control:
                assert control["type"] == "rotary" and len(control["options"]) > 1 and all(control["options"]), control
            seen.add(control["parameter"])
            check_anchor(control, 1.0 if control["type"] == "treadle" else 0.3)
            if "lever_tip" in control:
                assert control["type"] == "toggle" and "toggle_collar" in item, control
                assert control["lever_tip"] in {"black", "nickel"}, control
            if control["type"] == "rotary":
                used.add(control["sprite"])
                check_png(control["sprite"], (256, 256))
                assert control["sprite"].startswith("dial_top_"), item["id"]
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
    assert used == set(dials), used.symmetric_difference(dials)
    on_axis = coil_positions["coil_d1_on_axis_crossbeam"]
    angled = coil_positions["coil_d1_crossbeam"]
    centre = coil_positions["coil_d1_25cm_crossbeam"]
    edge = coil_positions["coil_d1_25cm_edge_crossbeam"]
    assert edge["x"] < centre["x"] == on_axis["x"] < angled["x"]
    assert edge["y"] == centre["y"] == on_axis["y"] == angled["y"]
    print(f"{len(included)} hardware entries, {rotary} rotary controls, {faders} faders, {treadles} treadles, and {toggles} toggles verified")


if __name__ == "__main__":
    main()
