"""Assemble an original lead phrase from FreePats CC0 direct guitar notes."""
import argparse
import ctypes
import ctypes.util
import math
import struct
import wave
from pathlib import Path

RATE = 48_000
SAMPLES = {
    "A3": ("G3_s4", 2),
    "C4": ("B3_s5", 1),
    "D4": ("C#4_s5", 1),
    "E4": ("E4_s6", 0),
    "G4": ("G4_s6", 0),
    "A4": ("B4_s6", -2),
}
# Seconds, note with source string, length, pick level, bend in semitones, vibrato depth.
PHRASE = [
    (0.10, "A3", 0.58, 0.76, 0, 0.14),
    (0.70, "C4", 0.40, 0.88, 0, 0.07),
    (1.08, "D4", 0.82, 0.95, 0.95, 0.14),
    (1.95, "G4", 0.68, 0.76, 0, 0.21),
    (2.59, "A4", 1.08, 0.91, 0, 0.23),
    (3.62, "G4", 0.17, 0.73, 0, 0),
    (3.78, "E4", 0.19, 0.79, 0, 0),
    (3.95, "D4", 0.16, 0.65, 0, 0),
    (4.10, "C4", 0.18, 0.88, 0, 0),
    (4.25, "A3", 0.49, 0.83, 0, 0.10),
    (4.76, "C4", 0.25, 0.65, 0, 0),
    (5.00, "D4", 0.26, 0.82, 0, 0),
    (5.25, "G4", 0.53, 0.90, 0, 0.13),
    (5.79, "A4", 1.57, 0.82, 0.55, 0.20),
]


class AudioInfo(ctypes.Structure):
    _fields_ = [("frames", ctypes.c_int64), ("sample_rate", ctypes.c_int), ("channels", ctypes.c_int),
                ("file_format", ctypes.c_int), ("sections", ctypes.c_int), ("seekable", ctypes.c_int)]


def open_decoder():
    library = ctypes.util.find_library("sndfile")
    if not library:
        raise RuntimeError("Install libsndfile to decode the FreePats samples.")
    decoder = ctypes.CDLL(library)
    decoder.sf_open.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(AudioInfo)]
    decoder.sf_open.restype = ctypes.c_void_p
    decoder.sf_readf_float.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_float), ctypes.c_int64]
    decoder.sf_readf_float.restype = ctypes.c_int64
    decoder.sf_close.argtypes = [ctypes.c_void_p]
    return decoder


def read_note(decoder, root, note, soft):
    variant = "_soft" if soft else ""
    matches = sorted(root.glob(f"{note}{variant}_[0-9][0-9].flac"))
    if not matches and soft:
        return read_note(decoder, root, note, False)
    if not matches:
        raise RuntimeError(f"No FreePats source for {note}")
    info = AudioInfo()
    handle = decoder.sf_open(str(matches[0]).encode(), 0x10, ctypes.byref(info))
    if not handle:
        raise RuntimeError(f"Cannot decode {matches[0]}")
    try:
        if not 1 <= info.channels <= 2 or not 1 <= info.frames <= 4_000_000:
            raise RuntimeError(f"Unexpected audio format in {matches[0]}")
        buffer = (ctypes.c_float * (info.frames * info.channels))()
        count = decoder.sf_readf_float(handle, buffer, info.frames)
        samples = [sum(buffer[i * info.channels + c] for c in range(info.channels)) / info.channels
                   for i in range(count)]
        peak = max(map(abs, samples))
        onset = next(i for i, sample in enumerate(samples) if abs(sample) >= peak * 0.025)
        return samples[max(0, onset - int(info.sample_rate * 0.003)):], info.sample_rate
    finally:
        decoder.sf_close(handle)


def render(root):
    decoder = open_decoder()
    notes = {(note, soft): read_note(decoder, root, sample, soft)
             for note, (sample, _) in SAMPLES.items() for soft in (False, True)}
    samples = [0.0] * int(RATE * 7.6)
    for start, note, duration, velocity, bend, vibrato in PHRASE:
        source, source_rate = notes[note, velocity < 0.80]
        transposition = SAMPLES[note][1]
        source_position = 0.0
        offset = round(start * RATE)
        for frame in range(round(duration * RATE)):
            time = frame / RATE
            source_index = int(source_position)
            if source_index + 2 >= len(source):
                break
            fraction = source_position - source_index
            value = source[source_index] * (1 - fraction) + source[source_index + 1] * fraction
            attack = min(1.0, time / 0.002)
            release = min(1.0, (duration - time) / 0.082)
            samples[offset + frame] += value * velocity * attack * release * release
            bent = bend * min(1.0, max(0.0, (time - 0.035) / 0.16))
            vibrato_depth = vibrato * min(1.0, max(0.0, (time - 0.14) / 0.22))
            semitones = transposition + bent + vibrato_depth * math.sin(2 * math.pi * 5.35 * time)
            source_position += source_rate / RATE * (2 ** (semitones / 12))
    peak = max(map(abs, samples))
    return [round(value * 0.38 * 32767 / peak) for value in samples]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sample_folder", type=Path, help="FreePats samples/bridge directory")
    parser.add_argument("output", type=Path)
    options = parser.parse_args()
    samples = render(options.sample_folder)
    options.output.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(options.output), "wb") as output:
        output.setparams((1, 2, RATE, 0, "NONE", "Uncompressed"))
        output.writeframes(struct.pack(f"<{len(samples)}h", *samples))


if __name__ == "__main__":
    main()
