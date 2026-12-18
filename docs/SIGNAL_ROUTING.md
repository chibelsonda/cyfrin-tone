# Multi-path signal routing

Start in Studio with **Split → Load rig template → Four amplifier rig**. The button reads **Route** in an advanced rig. Save the current sound before loading a template. Templates replace the rig controls and select factory equipment. Routing Undo restores connections and path settings. It does not restore the previous effect parameters or files.

[Original brief](CYFRIN_TONE_ADVANCED_MULTI_PATH_SIGNAL_CHAIN.md) · [Native four-amp view](routing/four-amps.png) · [Wet-Dry-Wet view](routing/wet-dry-wet.png) · [Tests](../TESTING.md#multi-path-routing) · [Measurements](../PERFORMANCE.md#multi-path-routing)

## Edit the chain

1. Select a tile and choose **Split → Split at selection**. The selected processor occupies the first path. Empty parallel lanes carry the split input at unity. Use **Add split after chain** for another pair at the output. A split on a tile inside a path nests the new pair there.
2. Drag gear from the browser to a lane. The left and right halves of a tile insert before and after it. Drop a catalog amp or cabinet model onto the matching tile to replace its model. Move a tile between paths to keep its settings. Alt-drag copies a primary slot into its available second instance.
3. Click a path label for the mixer. Right-click it or use **Route → Edit paths** for naming, ordering, collapse, recording and MIDI. **Bring next effect into this path** and **Move last effect after merge** move equipment across the join. **Remove branch and its equipment** removes its contents too. Undo and Redo cover topology edits.
4. **Route → Workspace** adjusts height, zoom, focus and fit. Scroll long or tall rigs. Collapsing a path hides its contents while its audio keeps running.
5. **Join all paths in series** flattens the registered slots in cable order and drops the mixers, additional amp/cabinet pairs and tap assignments. Use **Quick A/B split** for the original two-branch mixer.

The ten [templates](../src/core/graph/RoutingTemplates.cpp) cover classic serial, dual, triple and four amps, Wet-Dry-Wet lead, dual cabinets, parallel distortion, parallel compression, ambient lead and frequency-split bass.

## Routes and limits

The [graph](../src/core/graph/PathGraph.h) describes a series-parallel directed acyclic graph. Each split feeds its own merge. The four-pair limit allows up to 16 named ports across successive splits. Nested routes share a budget of four simultaneous paths. An advanced rig permits up to 24 installed processors, including bypassed devices and two stages per additional amp/cab pair. Each registered effect has two independent slots. Duplicate branch is available for flat parallel branches whose primary devices all have free second slots. External feedback, unpaired merges and arbitrary cross-connections are unsupported.

### Serial

The original serial and quick A/B formats retain their processing and latency conventions.

```mermaid
flowchart LR
  IN[Input] --> Gate --> Drive --> Amp --> Cabinet --> Delay --> OUT[Output]
```

### Parallel

A parallel split sends the full stereo signal to each lane. Default **1/N gain** divides the returns by the branch count, including muted paths. Disable it for manual summing. Trim the merge to leave headroom when the sounds are correlated.

```mermaid
flowchart LR
  IN[Input] --> S{Split}
  S --> Overdrive --> A[Return A] --> M{Merge}
  S --> Distortion --> B[Return B] --> M
  M --> Amp --> Cabinet --> OUT[Output]
```

### Triple amplifier

All four amps can run independent circuit models or NAM captures. Each cabinet can use a factory response or a WAV IR. To add a third or fourth rig, right-click its path label and choose **Add amp and cabinet**. Drop pedals before the amp, between the amp and cabinet or after the cabinet. To change a model, drop the matching item from Gear onto its tile.

For the additional rigs, right-click the label for **Amplifier and NAM** or **Cabinet and IR**. Choose **Primary microphone** or **Second microphone** on a compatible factory cabinet, then **Precise position…** to adjust placement. Click the path label for amp gain, master, cabinet level and a selector for voicing, capture calibration, mic blend, delay and bypass. A capture that includes its own speaker can bypass the cabinet automatically. Enable **Keep cabinet with full-rig NAM** to stack them.

```mermaid
flowchart LR
  IN[Input] --> S{Split}
  S --> British --> CA[Cabinet A] --> M{Merge}
  S --> Clean --> CB[Cabinet B] --> M
  S --> Boost --> Lead --> CC[Cabinet C] --> M
  M --> OUT[Output]
```

### Multiple splits and merges

After an inner merge its output continues along its parent path. After the outer merge the next split receives that complete mix.

```mermaid
flowchart LR
  IN[Input] --> S1{Split 1}
  S1 --> S2{Split 2}
  S2 --> Drive --> M2{Merge 2}
  S2 --> Boost --> M2
  M2 --> Amp --> M1{Merge 1}
  S1 --> Clean --> M1
  M1 --> S3{Split 3}
  S3 --> Chorus --> M3{Merge 3}
  S3 --> Delay --> M3
  M3 --> OUT[Output]
```

### Wet-Dry-Wet

The center carries the processed amp and cabinet tone. Both effects start at 100% wet, with the returns at −9 dB and automatic division disabled. Reducing an effect's wet mix introduces another copy of the direct sound. The main output carries the stereo mix. On a four-output standalone bus, selected paths can also feed outputs 3/4 after balance and return gain. The project headphone cue takes priority on that pair.

```mermaid
flowchart LR
  IN[Input] --> Amp --> Cabinet --> S{Split}
  S --> D[Wet delay left] --> M{Stereo sum}
  S --> C[Direct tone center] --> M
  S --> R[Wet reverb right] --> M
  M --> OUT[Outputs 1 and 2]
```

### Post-amp FX loop

For a standard amp, select the amp tile and choose **Route → Post-amp FX loop**. For either additional amp, right-click the path label and choose **Post-amp FX loop**. Drag effects into **Post-amp FX**. The Direct lane must stay empty. Use 100% Loop wet for serial operation or reduce it for a parallel return. Set Send and Return on the FX lane. Bypassing the loop selects Direct. The current amp and NAM interfaces expose one complete stage, so the return sits after the amp. Each loop uses a split group and one extra simultaneous path. When all four paths are occupied, drop serial effects directly between the amp and cabinet.

```mermaid
flowchart LR
  IN[Input] --> Amp[Complete amp] --> S{Post-amp split}
  S --> Direct --> M{Loop mix}
  S --> Send --> Chorus --> Delay --> Return --> M
  M --> Cabinet --> OUT[Output]
```

## Mix and automate

- **Send**, **Return** and **Merge** run from −90 dB (silence) to +12 dB. Pan is stereo balance from full left to full right. Input and output meters turn red at full scale. Path names accept up to 23 UTF-8 bytes.
- **Mute** cuts the return. **Solo** isolates one or more siblings. **Invert** flips polarity. **Bypass** substitutes the time-aligned lane source. Individual pedal bypass affects only that device. Muted lanes keep processing so envelopes and tails advance. With spillover enabled, preset recall can preserve removed delays and reverbs at the end of nested paths for up to four seconds. The tail uses the previous path balance, gain, polarity, offset and merge levels. A different processor downstream, a new split or another recall can cut it short.
- **Stereo L / R** isolates one channel on each path. A mono bus feeds both at half return weight. **Frequency crossover** splits low and high bands at 40–8,000 Hz. **A/B linear blend** and **A/B equal power** share the existing ABY and Blend controls across all such pairs.
- Use **Automation and MIDI** to assign each of four fixed host macros to one path gain, balance, mute, bypass, send, merge trim or loop mix. Standalone supports MIDI Learn for those macros and A/B expression. The assignment lives in the graph. The mapped value takes precedence during playback.

## Recording taps

In standalone, enable saving Processed. Before starting a take, choose **Record path before fader** for each wanted path and **Record merge output** once per wanted group. Enable Dry DI for later reamping. Each tap uses the same render and recording clock. The path tap follows processing, bypass and offset and precedes pan, solo, mute and return gain. The merge tap includes the merge trim. A final merge can still precede shared effects and the output controls.

```mermaid
flowchart LR
  IN[Input] --> DI[Dry DI.wav]
  IN --> S{Split}
  S --> A[Path A] --> FA[Fader A] --> M{Merge}
  S --> B[Path B] --> FB[Fader B] --> M
  A --> TA[Path A.wav]
  B --> TB[Path B.wav]
  M --> TM[Merge 1.wav]
  M --> FX[Shared effects and output] --> P[Processed.wav]
```

Each tap produces a stereo WAV named by stable port letter or merge number. In a [multitrack project](RECORDING_PROJECTS.md#record-parallel-paths), the primary rig adds one muted track per tap. Outside a project, keep the files in the take folder. Armed taps support blocks up to 8,192 samples. Reamping uses the saved rig and automation. Keep referenced external files available.

## Latency compensation

The [engine](../src/core/audio/EnginePaths.cpp) measures arrivals in samples relative to the graph input. At each join the longest algorithmic path sets the time for all returns. The recorder receives each selected tap delayed to the graph output clock, then applies its ordinary processed alignment once. The diagram shows the impulse test with a low-latency cabinet and a gate lookahead.

```mermaid
flowchart LR
  IN[Impulse] --> S{Split}
  S --> A[0 samples] --> DA[Add 128] --> M{At sample 128}
  S --> B[64 samples] --> DB[Add 64] --> M
  S --> C[128 samples] --> M
  M --> OUT[One impulse]
```

Manual Offset adds 0–2,048 samples of intentional delay. The engine leaves musical echoes, modulation, predelay and filter phase in the sound. Different cabinets can still cancel at some frequencies. Check the result in mono.
