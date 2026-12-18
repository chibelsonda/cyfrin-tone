"""Pack the isolated cells of the approved RGBA sheets into lossless JUCE resources.

Pillow measures coverage. FFmpeg extracts and downsamples the photographic layers.
No network, generative model or graphics tool is involved in a normal app build.
"""

import argparse
import re
import subprocess
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
from collection import (
    ATLASES,
    FIXTURES,
    COLLECTION,
    WIDTHS,
    CONNECTIONS,
    GRIP_DIALS,
    OVERHEAD_DIALS,
    OVERHEAD_PARTS,
)

STUDIO = Path(__file__).resolve().parents[2] / "assets/hardware/studio"
TARGET = STUDIO / "layers"


def extract(job):
    source, rect, file, filters = job
    target = TARGET / file
    if target.exists() and target.stat().st_mtime > max(
        p.stat().st_mtime for p in (source, Path(__file__), Path(__file__).with_name("collection.py"))
    ):
        return
    x, y, right, bottom = rect
    crop = f"crop={right - x}:{bottom - y}:{x}:{y}"
    subprocess.run(
        [
            "ffmpeg",
            "-loglevel",
            "error",
            "-y",
            "-i",
            str(source),
            "-filter_threads",
            "1",
            "-vf",
            crop + "," + filters,
            "-threads",
            "1",
            "-pix_fmt",
            "rgba",
            str(target),
        ],
        check=True,
    )


def cells(sheet, columns, rows):
    """Bound opaque pixels in each grid cell, keeping a fringe for antialiasing."""
    path = STUDIO / "masters" / (sheet + ".png")
    with Image.open(path) as image:
        alpha = image.getchannel("A")
    if alpha.width % columns or alpha.height % rows:
        raise ValueError(f"Uneven cell grid in {path.name}")
    width, height = alpha.width // columns, alpha.height // rows
    for row in range(rows):
        for col in range(columns):
            x, y = col * width, row * height
            area = alpha.crop((x, y, x + width, y + height))
            bounds = area.point([0] * 128 + [255] * 128).getbbox()
            if not bounds:
                raise ValueError(f"Empty cell in {path.name} at {col}, {row}")
            left, top, right, bottom = bounds
            yield (
                path,
                (
                    x + max(0, left - 2),
                    y + max(0, top - 2),
                    x + min(area.width, right + 2),
                    y + min(area.height, bottom + 2),
                ),
            )


def scale(w, h):
    return f"scale={w}:{h}:flags=lanczos"


def resources():
    # The camera looks straight down the shaft. Fit each round part to a square
    # so the index, cap and retaining washer share the same centre at any scale.
    parts = zip(OVERHEAD_PARTS, cells("overhead", 3, 2), strict=True)
    knobs = zip(OVERHEAD_DIALS, cells("overhead_dials", 3, 2), strict=True)
    grips = zip(GRIP_DIALS, cells("grip_dials", 3, 1), strict=True)
    caps = (("dial_top_" + name, cell) for name, cell in (*knobs, *grips))
    for key, (path, bounds) in (*parts, *caps):
        filters = "lut=a='clip((val-10)*255/235,0,255)',"
        if key.startswith("dial_"):
            filters += scale(224, 224) + ",pad=256:256:16:16:color=black@0"
        else:
            filters += scale(192, 192)
        yield path, bounds, key + ".png", filters
    for (key, size), (path, bounds) in zip(FIXTURES.items(), cells("fixtures", len(FIXTURES), 1), strict=True):
        yield path, bounds, "mount_" + key + ".png", scale(*size)
    washer = STUDIO / "masters/washer.png"
    with Image.open(washer) as image:
        yield washer, (0, 0, *image.size), "washer_jack.png", scale(96, 144)
    # Preserve the full source height so cable plugs keep their original jack registration.
    for family, (split, _) in CONNECTIONS.items():
        path = STUDIO / "masters/plugs" / (family + ".png")
        with Image.open(path) as image:
            width, height = image.size
        for side, (start, end) in enumerate(((0, split), (split, width))):
            yield path, (start, 0, end, height), f"plug_{family}_{side}.png", scale(-1, 768)
    rectangles = {}
    for sheet, (columns, names) in ATLASES.items():
        finishes = names.split()
        rectangles.update(zip(finishes, cells(sheet, columns, len(finishes) // columns), strict=True))
    if set(rectangles) != {spec[1] for spec in COLLECTION.values()}:
        raise ValueError("Source finishes must match the active pedal collection")
    # Reuse identical blank plates. Model-specific printing and controls are fitted by JUCE.
    for size, finish in sorted({(s[0], s[1]) for s in COLLECTION.values()}):
        path, bounds = rectangles[finish]
        width = WIDTHS[size]
        assert width < 8.8
        for prefix, height in (("case", 512), ("tile", 224)):
            face = round(height * width / 10)
            total = round(height * (width + 4.4) / 10)
            # Suppress faint matte noise before resampling the outline. Preserve edge coverage.
            filters = (
                "lut=a='clip((val-10)*255/235,0,255)',"
                + scale(face, round(height * 0.88))
                + f",pad={total}:{height}:(ow-iw)/2:(oh-ih)/2:color=black@0"
            )
            yield path, bounds, f"{prefix}_{size}_{finish}.png", filters


def audit(jobs):
    """Check both sides of the pipeline, including source-only cable crops and CMake's PNG glob."""
    root = STUDIO.parents[2]
    manifest = (STUDIO.parent / "manifest.json").read_text()
    code = "\n".join(path.read_text() for path in (root / "src/ui").rglob("*.cpp"))
    cmake = (root / "CMakeLists.txt").read_text()
    direct = {root / name for name in re.findall(r"assets/hardware/[\w/.-]+\.png", cmake)}
    layers = {TARGET / job[2] for job in jobs}
    inputs = {job[0] for job in jobs}
    expected = direct | layers | inputs
    actual = set(STUDIO.parent.rglob("*.png"))
    problems = [f"Missing {p.name}" for p in expected - actual]
    problems.extend(f"Unused {p.name}" for p in actual - expected)
    for path in direct | layers:
        key = path.name.replace(".", "_")
        if f'"{path.name}"' not in manifest and f'"{key}"' not in code:
            problems.append(f"No control or manifest reference to {path.name}")
    if problems:
        raise ValueError("\n".join(sorted(problems)))
    print(f"Verified {len(inputs)} pack inputs, {len(layers)} layers and {len(direct)} direct resources")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true", help="Audit the image inventory without writing files")
    jobs = list(resources())
    if not parser.parse_args().check:
        TARGET.mkdir(exist_ok=True)
        with ThreadPoolExecutor(max_workers=4) as workers:
            list(workers.map(extract, jobs))
    audit(jobs)
