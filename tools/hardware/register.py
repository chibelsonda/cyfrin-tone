"""Register the projected Studio collection and package its RGBA layers."""

import json
from pathlib import Path

from collection import AMPLIFIERS, COLLECTION, DIALS, WIDTHS, CONNECTIONS

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "assets/hardware"
HEIGHT = 512


def project(entry, spec):
    """Retain parameter IDs and step names. All screen ordinates are fractions of the rendered stage."""
    key = entry["id"]
    size, finish, ink, family, pattern, jack = spec
    w = WIDTHS[size]
    full = w + 4.4
    face = w / full
    controls = entry["controls"]
    treadle = pattern == "T"
    eq = controls[0]["type"] == "vertical_fader"
    dense = len(pattern) == 3
    low = not (dense or eq or treadle)
    single = low and len(pattern) == 1
    title = (0.557 if single else 0.657) if low else 0.142
    foot = 1.12 if treadle else 1.32 if w >= 7 else 1.22
    x, y = 0.5, 0.79 if single else 0.816
    led = 0.5 if single else 0.5 + face * 0.232
    housing = size + "_" + finish
    guard = finish in ("steel", "claret", "plum", "wine")
    if guard:
        y = min(y, 0.798)

    def anchor(x, y, size):
        return dict(x=round(x, 6), y=round(y, 6), diameter=round(size / full, 6))

    def rotary(control, cx, cy, size):
        control.update(anchor(cx, cy, size))
        if control["type"] == "rotary":
            control["sprite"] = "dial_top_" + family + ".png"
        elif control["type"] == "toggle":
            control.pop("sprite", None)

    if treadle:
        expression = key == "expression_pitch"
        for i, control in enumerate(controls[:-1]):
            rotary(control, 0.5 + (i - 1) * face * 0.243, 0.302, 1.06)
        controls[-1].update(
            anchor(0.5, 0.546 if expression else 0.467, w - 1.65),
            height=0.327 if expression else 0.466,
            sprite="mount_tread.png",
        )
    elif eq:
        spacing = (w - 0.84) / len(controls)
        for i, control in enumerate(controls):
            x_pos = 0.5 + (i - (len(controls) - 1) / 2) * spacing / full
            control.update(anchor(x_pos, 0.44, spacing * 0.96), travel=0.332)
    else:
        rows = [int(n) for n in pattern]
        assert sum(rows) == len(controls)
        positions = {
            1: [0.265 if low else 0.462],
            2: [0.227, 0.467] if low else [0.355, 0.595],
            3: [0.316, 0.49, 0.664],
        }[len(rows)]
        # One drill size per pedal. Allow room for the scale in the busiest row
        # and leave the raised side rails clear on guarded enclosures.
        span = w * (0.696 if guard else 0.838)
        dial = min(1.17 if dense else 1.50, w * 0.28, span * 0.90 / max(rows))
        tick = 0
        for count, cy in zip(rows, positions):
            step = span / count
            for i in range(count):
                control = controls[tick]
                tick += 1
                diameter = dial
                if control["type"] == "toggle":
                    limit = 1.17 if dense else 1.83
                    if family == "trim":
                        limit *= 0.89
                    diameter = min(1.44, min(step * 0.94, limit) * 1.06)
                if count == 1 and pattern in ("31", "121") and control["type"] == "toggle":
                    diameter = 1.32
                cx = 0.5 + (i - (count - 1) / 2) * step / full
                rotary(control, cx, cy, diameter)
    # Cable-free previews use the same projection as the stage with a fixed crop.
    margin = 2.12 / full
    name = "case_" + housing + ".png"
    # The expression pedal originally had a drawn connection. Use the matching
    # treadle photograph at its own measured height and narrower width.
    connection = "wah" if jack == "expression_pitch" else jack
    axis = 0.240 if jack == "expression_pitch" else CONNECTIONS[connection][1]
    jacks = [
        dict(
            x=round(0.5 + side * face * 0.5, 6),
            y=axis,
            sprite=f"plug_{connection}_{i}.png",
            scale=0.61 if jack == "expression_pitch" else 1.0,
        )
        for i, side in enumerate((-1, 1))
    ]
    if jack == "expression_pitch":
        for socket in jacks:
            socket["source_y"] = CONNECTIONS[connection][1]
    return dict(
        id=key,
        category="pedal",
        title=entry["title"],
        source="imagegen",
        image=name,
        panel=name,
        width=round(HEIGHT * full / 10),
        height=HEIGHT,
        thumbnail="tile_" + housing + ".png",
        photo_crop=[round(margin, 6), 0.053, round(1 - margin, 6), 0.947],
        face_width=round(face, 6),
        housing=housing,
        accent=ink,
        dark_ink=finish in ("silver", "ochre", "titanium"),
        title_y=title,
        jacks=jacks,
        controls=controls,
        switch=dict(parameter=entry["switch"]["parameter"], **anchor(x, y, foot)),
        indicator=anchor(led, 0.675 if single else y, 0.429 if w > 7.5 else 0.388),
    )


def register():
    path = ASSETS / "manifest.json"
    data = json.loads(path.read_text())
    pedals = {e["id"] for e in data["hardware"] if e["category"] == "pedal"}
    assert set(COLLECTION) == pedals
    for i, entry in enumerate(data["hardware"]):
        if entry["category"] == "pedal":
            data["hardware"][i] = project(entry, COLLECTION[entry["id"]])
        elif entry["category"] == "amplifier":
            for control in entry["controls"]:
                if control["type"] == "rotary":
                    control["sprite"] = "dial_top_" + AMPLIFIERS[entry["id"]] + ".png"
    data["studio"] = dict(
        layers=["jacks", "panel", "ink", "indicator", "controls", "switch"],
        rotary_radians_pi=[1.2, 2.8],
        switch_hit_padding=4,
        editor_height=864,
        dials={"dial_top_" + name + ".png": dict(cap_y=0.5) for name in DIALS},
    )
    path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    register()
