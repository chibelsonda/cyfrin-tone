"""Generate isolated REAPER LV2 fixtures from cyfrin-routing-review --host output."""

from pathlib import Path
import math
import struct
import sys
import wave

root = Path(sys.argv[1]).resolve()
with wave.open(str(root / 'source.wav'), 'wb') as stream:
    stream.setparams((2, 2, 48000, 0, 'NONE', 'not compressed'))
    for n in range(48000):
        sample = round(3200 * math.sin(n * .031))
        stream.writeframesraw(struct.pack('<hh', sample, sample))

for name in ('fourth', 'muted', 'automated'):
    data = (root / ('muted.txt' if name == 'muted' else 'fourth.txt')).read_text()
    body = '\n'.join(('            c|' if i else '             |') + data[i:i+2000]
                     for i in range(0, len(data), 2000))
    control = 'P route_macro_a 100' if name == 'automated' else 'P route_macro_a 50'
    project = f'''<REAPER_PROJECT 0.1 "7.86/linux-x86_64" 0 0
  PANLAW 1
  SAMPLERATE 48000 0 0
  RENDER_FILE "{root / (name + '.wav')}"
  RENDER_FMT 0 2 48000
  RENDER_RANGE 1 0 1 0 0
  RENDER_STEMS 0
  RENDER_DITHER 0
  <RENDER_CFG
    ZXZhdxgAAA==
  >
  <TRACK
    NAME "Synthetic DI"
    VOLPAN 1 0 -1 -1 1
    NCHAN 2
    FX 1
    MAINSEND 1 0
    <FXCHAIN
      BYPASS 0 0 0
      <LV2 "LV2: Cyfrin Tone (Cyfrin) (3->2ch)" urn:cyfrin:tone ""
        CFG 0 0 0 ""
        <IN_PINS
        >
        MIDI in 5 0
        P enabled 1
        {control}
        <STATE
          <S urn:cyfrin:tone:StateString 3
{body}
          >
        >
      >
      WAK 0 0
    >
    <ITEM
      POSITION 0
      LENGTH 1
      LOOP 0
      VOLPAN 1 0 1 -1
      PLAYRATE 1 0 0 -1 0 0.0025
      <SOURCE WAVE
        FILE "{root / 'source.wav'}"
      >
    >
  >
>
'''
    (root / (name + '.rpp')).write_text(project)
