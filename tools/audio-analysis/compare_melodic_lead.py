"""Render the original reference phrase and measure one change at a time."""

import argparse
import csv
import math
import struct
import subprocess
import sys
import tempfile
import wave
from array import array
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "tests/fixtures/audio/reference-di.wav"
ALTERNATE_CABINET = ROOT / "assets/impulse-responses/anvil-2x12.wav"
SWEEPS = (
    ("Preamp gain", "amp_gain", 44, 62),
    ("Input trim", "input", -8, 0),
    ("Compression ratio", "comp_ratio", 1.5, 3.6),
    ("Midrange EQ", "eq_gain", -1, 3.5),
    ("Cabinet high cut", "cab_high_cut", 4900, 7800),
    ("Delay time", "delay_time", 260, 405),
    ("Delay feedback", "delay_feedback", 14, 36),
    ("Delay mix", "delay_mix", 10, 26),
    ("Plate decay", "plate_decay", 1.6, 3.8),
    ("Plate pre-delay", "plate_pre_delay", 10, 46),
    ("Plate mix", "plate_mix", 8, 22),
)


def samples(path):
    data = path.read_bytes()
    if data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise ValueError(f"Invalid WAV header in {path}")
    format_info = frames = None
    pos = 12
    while pos + 8 <= len(data):
        tag, size = struct.unpack_from("<4sI", data, pos)
        start = pos + 8
        if start + size > len(data):
            raise ValueError(f"Truncated WAV chunk in {path}")
        if tag == b"fmt ":
            format_info = struct.unpack_from("<HHIIHH", data, start)
        elif tag == b"data":
            frames = array("f")
            frames.frombytes(data[start:start + size])
            if sys.byteorder != "little":
                frames.byteswap()
        pos = start + size + size % 2
    if format_info is None or frames is None:
        raise ValueError(f"Missing format or samples in {path}")
    encoding, channels, rate, _, _, bits = format_info
    if (encoding, channels, bits) != (3, 2, 32):
        raise ValueError(f"Expected stereo float WAV from cyfrin-render in {path}")
    return rate, frames


def decibels(amplitude):
    return round(20 * math.log10(max(amplitude, 1e-12)), 2)


def rms(signal):
    return math.sqrt(sum(value * value for value in signal) / len(signal))


def treble_rms(phrase, rate):
    # A 4 kHz second-order Butterworth high-pass on the mono sum.
    angle = 2 * math.pi * 4000 / rate
    cosine = math.cos(angle)
    alpha = math.sin(angle) / math.sqrt(2)
    b0 = (1 + cosine) / (2 * (1 + alpha))
    a1, a2 = -2 * cosine / (1 + alpha), (1 - alpha) / (1 + alpha)
    x1 = x2 = y1 = y2 = energy = 0.0
    for left, right in zip(phrase[::2], phrase[1::2]):
        value = (left + right) * 0.5
        filtered = b0 * (value - 2 * x1 + x2) - a1 * y1 - a2 * y2
        x2, x1 = x1, value
        y2, y1 = y1, filtered
        energy += filtered * filtered
    return math.sqrt(2 * energy / len(phrase))


def measure(path, dry_frames, expected_rate):
    rate, frames = samples(path)
    tail = frames[dry_frames * 2:(dry_frames + rate) * 2]
    if rate != expected_rate or len(tail) != 2 * rate or not all(map(math.isfinite, frames)):
        raise ValueError(f"Unexpected duration, rate or samples in {path}")
    peak = max(map(abs, frames))
    if peak >= 1.0:
        raise ValueError(f"Reference render reached full scale in {path}")
    phrase = frames[:dry_frames * 2]
    side = [(left - right) * 0.5 for left, right in zip(tail[::2], tail[1::2])]
    return (decibels(peak), decibels(rms(phrase)), decibels(treble_rms(phrase, rate)),
            decibels(rms(tail)), decibels(rms(side)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", type=Path, help="Path to the cyfrin-render executable")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with wave.open(str(SOURCE)) as original:
        dry_frames, rate = original.getnframes(), original.getframerate()

    def render(path, settings):
        subprocess.run([str(args.renderer.resolve()), "--render", str(SOURCE), str(path), "melodic-lead", *settings],
                       check=True, capture_output=True, text=True)
        return measure(path, dry_frames, rate)

    rows = [("Reference", "Factory settings", *render(args.output / "melodic-lead.wav", []))]
    with tempfile.TemporaryDirectory(dir=args.output) as directory:
        scratch = Path(directory) / "comparison.wav"
        for name, parameter, lower, higher in SWEEPS:
            for value in (lower, higher):
                setting = f"{parameter}={value}"
                rows.append((name, setting, *render(scratch, ["--set", setting])))
        rows.append(("Cabinet IR", ALTERNATE_CABINET.name, *render(scratch, [str(ALTERNATE_CABINET)])))
        rows.append(("Space bypassed", "delay=off, plate=off",
                     *render(scratch, ["--set", "delay_on=0", "--set", "plate_on=0"])))

    with (args.output / "comparisons.csv").open("w", newline="", encoding="utf-8") as report:
        writer = csv.writer(report)
        writer.writerow(("Variation", "Setting", "Peak dBFS", "Phrase RMS dBFS", "4 kHz high-pass RMS dBFS",
                         "Tail RMS dBFS", "Tail side RMS dBFS"))
        writer.writerows(rows)


if __name__ == "__main__":
    main()
