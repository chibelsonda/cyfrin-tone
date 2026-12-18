"""Prepare or check a local REAPER render of the deterministic Recorder transfer fixture."""

import argparse
from array import array
import json
from pathlib import Path
import subprocess
import sys


def prepare(folder):
    """Create a fresh host project with no time stretching, fades, panning or render tail."""
    stems = folder / "Automation Stems"
    manifest = json.loads((stems / "manifest.json").read_text(encoding="utf-8"))
    files = ["Group 1.wav", "02 Lead.wav", "Hall Return.wav"]
    if [entry["file"] for entry in manifest["stems"]] != files or manifest["sampleRate"] != 48000:
        raise ValueError("Unexpected Recorder fixture")
    if any(entry["frames"] != 15000 for entry in manifest["stems"]):
        raise ValueError("Unexpected stem length")
    if any(c in str(folder) for c in '"\n\r') or (folder / "REAPER.wav").exists():
        raise ValueError("Use an unused fixture without quotes or line breaks in the path")
    project = f'''<REAPER_PROJECT 0.1 "7.0/linux-x86_64" 0
  SAMPLERATE 48000 0 0
  TEMPO 100 4 4
  RENDER_FILE "{folder / 'REAPER.wav'}"
  RENDER_PATTERN ""
  RENDER_FMT 0 2 48000
  RENDER_1X 0
  RENDER_RANGE 1 0 0.3125 0 0
  <RENDER_CFG
    ZXZhdxgAAA==
  >
'''
    for name in files:
        project += f'''  <TRACK
    NAME "{name}"
    VOLPAN 1 0 -1 -1 1
    <ITEM
      POSITION 0
      LENGTH 0.3125
      FADEIN 1 0 0 1 0 0 0
      FADEOUT 1 0 0 1 0 0 0
      PLAYRATE 1 0 0 -1 0 0.0025
      <SOURCE WAVE
        FILE "{stems / name}"
      >
    >
  >
'''
    with (folder / "Transfer.rpp").open("x", encoding="utf-8") as output:
        output.write(project + ">\n")


def samples(file):
    """Decode interleaved PCM at the original rate without a Python audio dependency."""
    data = subprocess.check_output(["ffmpeg", "-v", "error", "-i", str(file), "-f", "f32le", "-"])
    result = array("f", data)
    if sys.byteorder == "big":
        result.byteswap()
    if len(result) != 30000:
        raise ValueError(f"Unexpected sample count in {file}")
    return result


def check(folder):
    """Compare all samples, including the two impulses placed at the range boundaries."""
    reference = samples(folder / "Solo.wav")
    host = samples(folder / "REAPER.wav")
    if not (host[0] - host[2] > 0.2 and host[-2] - host[-4] < -0.2):
        raise ValueError("Host shifted one or both transients")
    peak = max(abs(a - b) for a, b in zip(host, reference))
    print(f"REAPER 15000 frames, first/last transients aligned, peak error {peak:.9g}, limit 1e-6")
    if not peak < 1e-6:
        raise ValueError("Host sum exceeds tolerance")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["prepare", "check"])
    parser.add_argument("folder", type=Path, help="Automation directory from the recording-project fixture")
    args = parser.parse_args()
    (prepare if args.action == "prepare" else check)(args.folder.resolve())
