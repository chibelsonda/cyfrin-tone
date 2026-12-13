"""Prepare a level-matched listening comparison from the original lead phrase."""

import argparse
import csv
import re
import subprocess
import tempfile
import wave
from pathlib import Path

from compare_melodic_lead import SOURCE, decibels, rms, samples


TARGET_LUFS = -23.0
CLIPS = (
    ("A", "Orison Lead", "orison-lead", ()),
    ("B", "Melodic Lead", "melodic-lead", ()),
    ("C", "Melodic Lead with delay and plate bypassed", "melodic-lead", ("delay_on=0", "plate_on=0")),
)


def run(command):
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(result.stderr.strip() or f"{command[0]} exited with status {result.returncode}")
    return result


def render(renderer, path, preset, overrides):
    flags = [flag for value in overrides for flag in ("--set", value)]
    run([str(renderer.resolve()), "--render", str(SOURCE), str(path), preset, *flags])


def loudness(path, phrase_frames=None):
    meter = "ebur128=peak=true:framelog=verbose"
    if phrase_frames is not None:
        meter = f"atrim=end_sample={phrase_frames},{meter}"
    summary = run(["ffmpeg", "-hide_banner", "-nostats", "-i", str(path),
                   "-af", meter, "-f", "null", "-"]).stderr.rsplit("Summary:", 1)[-1]
    integrated = re.search(r"^\s*I:\s+(-?\d+(?:\.\d+)?)\s+LUFS\s*$", summary, re.MULTILINE)
    peak = re.search(r"^\s*Peak:\s+(-?\d+(?:\.\d+)?)\s+dBFS\s*$", summary, re.MULTILINE)
    if integrated is None or peak is None:
        raise ValueError(f"No measurable integrated loudness or true peak in {path}")
    return float(integrated[1]), float(peak[1])


def loudness_gain(original_lufs):
    return round(TARGET_LUFS - original_lufs, 2)


def match_clip(source, target, phrase_frames, gain):
    run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", str(source),
         "-map", "0:a:0", "-af", f"volume={gain}dB", "-c:a", "pcm_s24le", str(target)])
    matched_lufs, _ = loudness(target, phrase_frames)
    _, true_peak = loudness(target)
    if abs(matched_lufs - TARGET_LUFS) > 0.15 or true_peak > -1.0:
        raise ValueError(f"Listening level or true peak outside the target in {target}")
    return matched_lufs, true_peak


def portion(frames, rate, start, end):
    return frames[2 * round(start * rate):2 * round(end * rate)]


def held_note_levels(frames, rate):
    return rms(portion(frames, rate, 5.90, 6.15)), rms(portion(frames, rate, 6.95, 7.20))


def first_pick_contrast(frames, rate):
    first_pick = max(map(abs, portion(frames, rate, 0.10, 0.135)))
    first_body = rms(portion(frames, rate, 0.26, 0.40))
    return decibels(first_pick / first_body)


def note_readings(path):
    rate, frames = samples(path)
    early_sustain, late_sustain = held_note_levels(frames, rate)
    return first_pick_contrast(frames, rate), decibels(late_sustain / early_sustain)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", type=Path, help="Path to the cyfrin-render executable")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with wave.open(str(SOURCE)) as original:
        phrase_frames = original.getnframes()

    rows = []
    with tempfile.TemporaryDirectory(dir=args.output) as directory:
        scratch = Path(directory) / "render.wav"
        for letter, title, preset, overrides in CLIPS:
            render(args.renderer, scratch, preset, overrides)
            original_lufs, _ = loudness(scratch, phrase_frames)
            gain = loudness_gain(original_lufs)
            suffix = "-space-bypassed" if overrides else ""
            path = args.output / f"{letter}-{preset}{suffix}.wav"
            matched_lufs, true_peak = match_clip(scratch, path, phrase_frames, gain)
            rows.append((letter, title, original_lufs, gain, matched_lufs, true_peak, *note_readings(scratch)))

    with (args.output / "listening-levels.csv").open("w", newline="", encoding="utf-8") as report:
        writer = csv.writer(report)
        writer.writerow(("Clip", "Rig", "Original phrase LUFS", "Gain applied dB", "Matched phrase LUFS",
                         "True peak dBTP", "First pick peak to body dB", "Held note late to early RMS dB"))
        writer.writerows(rows)


if __name__ == "__main__":
    main()
