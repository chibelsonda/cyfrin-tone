"""Render level-matched noise-control previews from Cyfrin Tone's guitar DI fixture."""

import argparse
from array import array
import csv
import math
from pathlib import Path
import random
import tempfile
import wave

from compare_melodic_lead import SOURCE, decibels, rms, samples
from make_melodic_lead_listening import loudness, loudness_gain, match_clip, run

MODES = (
    ("standard", "noise-general-cleanup", "standard_gate_on"),
    ("hard", "noise-tight-metal", "hard_gate_on"),
    ("soft", "noise-smooth-melodic", "soft_gate_on"),
    ("adaptive", "noise-adaptive-room", "adaptive_gate_on"),
    ("studio", "noise-studio-precision", "studio_gate_on"),
    ("keyed", "noise-keyed-high-gain", "keyed_gate_on"),
    ("continuous", "noise-continuous-reduction", "spectral_suppressor_on"),
    ("expander", "noise-blues-dynamics", "expander_on"),
)

INTRO_SECONDS = 1.3
QUIET_WINDOW = (0.55, 1.25)
PICK_WINDOW = (1.4, 1.46)
HELD_WINDOW = (INTRO_SECONDS + 6.95, INTRO_SECONDS + 7.20)


def noisy_reference(path):
    with wave.open(str(SOURCE), "rb") as source:
        rate = source.getframerate()
        assert source.getnchannels() == 1 and source.getsampwidth() == 2
        original = array("h", source.readframes(source.getnframes()))
    intro = round(rate * INTRO_SECONDS)
    frames = array("h", [0] * intro) + original + array("h", [0] * rate)
    rng = random.Random(624)
    for i, sample in enumerate(frames):
        hum = 4.5 * math.sin(2 * math.pi * 60 * i / rate)
        frames[i] = max(-32768, min(32767, round(sample + hum + rng.gauss(0, 3.5))))
    with wave.open(str(path), "wb") as target:
        target.setparams((1, 2, rate, 0, "NONE", "PCM"))
        target.writeframes(frames.tobytes())
    return intro + len(original)


def measure(path):
    rate, audio = samples(path)
    return tuple(decibels(rms(audio[2 * round(a * rate):2 * round(b * rate)]))
                 for a, b in (QUIET_WINDOW, PICK_WINDOW, HELD_WINDOW))


def render(renderer, source, output, preset, overrides):
    flags = [flag for override in overrides for flag in ("--set", override)]
    result = run([str(renderer.resolve()), "--render", str(source), str(output), preset, *flags])
    if "Frames at or above full scale: 0" not in result.stdout:
        raise ValueError(f"Clipped output in {output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    source = args.output / "guitar-with-added-noise.wav"
    phrase_frames = noisy_reference(source)

    with tempfile.TemporaryDirectory() as directory, (args.output / "measurements.csv").open("w", newline="") as report:
        scratch = Path(directory) / "render.wav"
        writer = csv.writer(report)
        writer.writerow(("Mode", "Render", "Phrase LUFS", "Matched noise dBFS", "Matched pick dBFS", "Matched held note dBFS"))
        for name, preset, switch in MODES:
            for label in ("bypass", "enabled"):
                render(args.renderer, source, scratch, preset, (f"{switch}={int(label == 'enabled')}",))
                integrated, _ = loudness(scratch, phrase_frames)
                gain = loudness_gain(integrated)
                preview = args.output / f"{name}-{label}.wav"
                match_clip(scratch, preview, phrase_frames, gain)
                writer.writerow((name, label, integrated, *[round(db + gain, 2) for db in measure(scratch)]))


if __name__ == "__main__":
    main()
