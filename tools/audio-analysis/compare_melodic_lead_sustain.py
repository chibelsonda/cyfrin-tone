"""Compare sustain settings and input trim on the original lead phrase."""

import argparse
import csv
import statistics
import tempfile
import wave
from pathlib import Path

from compare_melodic_lead import SOURCE, decibels, rms, samples
from make_melodic_lead_listening import (
    first_pick_contrast, held_note_levels, loudness, loudness_gain, match_clip, portion, render,
)


FAST_NOTE_STARTS = (3.62, 3.78, 3.95, 4.10, 4.25)
CANDIDATE = "comp_threshold=-30"
SETTINGS = ("", "amp_sustain=65", "amp_sustain=75", "amp_sustain=85", "amp_sustain=100",
            "comp_threshold=-26", "comp_threshold=-28", CANDIDATE, "comp_threshold=-32")
SPACE_SETTINGS = (("Enabled", ()), ("Bypassed", ("delay_on=0", "plate_on=0")))
READINGS = ("Original phrase LUFS", "Matching gain dB", "Original true peak dBTP",
            "Matched late note RMS dBFS", "Held note late to early RMS dB", "First pick peak to body dB",
            "Fast note median attack contrast dB")


def fast_attack_contrast(frames, rate):
    contrasts = []
    for onset in FAST_NOTE_STARTS:
        before = rms(portion(frames, rate, onset - 0.036, onset - 0.006))
        after = rms(portion(frames, rate, onset, onset + 0.035))
        contrasts.append(decibels(after / before))
    return statistics.median(contrasts)


def measure(path, gain):
    _, true_peak = loudness(path)
    if true_peak >= 0.0:
        raise ValueError(f"Reference render reached full scale in {path}")
    rate, frames = samples(path)
    early, late = held_note_levels(frames, rate)
    return (true_peak, round(decibels(late) + gain, 2), decibels(late / early),
            first_pick_contrast(frames, rate), fast_attack_contrast(frames, rate))


def sustain_cases():
    for setting in SETTINGS:
        change = (setting,) if setting else ()
        for space, overrides in SPACE_SETTINGS:
            clip = "D-melodic-lead-threshold-minus30.wav" if setting == CANDIDATE and not overrides else None
            yield (setting or "Factory settings", space), change + overrides, clip


def input_trim_cases():
    for trim in (-10, -4, 2):
        input_setting = f"input={trim}"
        factory_clip = "E-melodic-lead-hot-factory.wav" if trim == 2 else None
        candidate_clip = "F-melodic-lead-hot-threshold-minus30.wav" if trim == 2 else None
        yield (trim, "Factory"), (input_setting,), factory_clip
        yield (trim, "-30 dB"), (input_setting, CANDIDATE), candidate_clip


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", type=Path, help="Path to the cyfrin-render executable")
    parser.add_argument("output", type=Path)
    parser.add_argument("--input-trim", action="store_true", help="Compare the Relay candidate at three input trims")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with wave.open(str(SOURCE)) as original:
        phrase_frames = original.getnframes()

    if args.input_trim:
        cases, columns, filename = input_trim_cases(), ("Input trim dB", "Relay Threshold"), "input-trim-sweep.csv"
    else:
        cases, columns, filename = sustain_cases(), ("Setting", "Delay and plate"), "sustain-sweep.csv"

    rows = []
    with tempfile.TemporaryDirectory(dir=args.output) as directory:
        scratch = Path(directory) / "render.wav"
        for labels, overrides, clip in cases:
            render(args.renderer, scratch, "melodic-lead", overrides)
            phrase_lufs, _ = loudness(scratch, phrase_frames)
            gain = loudness_gain(phrase_lufs)
            rows.append((*labels, phrase_lufs, gain, *measure(scratch, gain)))
            if clip:
                match_clip(scratch, args.output / clip, phrase_frames, gain)

    with (args.output / filename).open("w", newline="", encoding="utf-8") as report:
        writer = csv.writer(report)
        writer.writerow((*columns, *READINGS))
        writer.writerows(rows)


if __name__ == "__main__":
    main()
