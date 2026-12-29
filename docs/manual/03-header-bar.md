# The header bar

![The header bar](images/03-header.png)

## Transport and track name

Below the title you see the host's play state, tempo, position (bar and beat) and, if the host provides it, the name of the track RackMorph is on.

## Timeline On and Manual Slot

The first button decides which slot you hear.

- **TIMELINE ON**: while the transport plays, the [timeline](07-timeline.md#nodes) decides. While it is stopped, or while the timeline has no nodes, you hear the **active slot**.
- **MANUAL SLOT**: you always hear the active slot.

The active slot is set by the speaker button of a slot card, by the **DRY** button, or by automating **Active Slot** from your DAW. It is slot 01 in a new project.

## Dry

**DRY** switches to manual mode and selects the neutral strip: no filtering, EQ, compression, drive or sends. [Input, Mix and Output](#input-glide-mix-and-output) still apply.

## Auto-Gain

With **AUTO-GAIN** on (default), RackMorph compensates the level that the drive and the compressors add or remove:

- the **Drive** of the strip, for each of the three types, so that a signal around -18 dBFS RMS keeps its level;
- the make-up gain of the [strip compressor](05-channel-strip.md#dynamics) and of [Crush Comp](06-fx-buses.md#crush-comp).

The EQ and filters are never compensated: a boost is as loud as you make it. Saturation and compression depend on how loud the signal is, so louder or quieter material is matched less closely. Set **Input** first, and use the **Fader** to fine-tune a slot.

The level matching of the Grit Bus and of the Crush Comp **Drive** is part of those effects and stays on.

## Input, Glide, Mix and Output

- **Input** trims the level going into RackMorph, from -24 to +24 dB. It is one setting for all slots and does not morph. Set it first, so that the drive and compressor thresholds respond the same way in every slot.
- **Glide** (0 ms to 2 s, default 25 ms) is the time constant with which the strip moves to new settings. It softens hard switches between slots and also applies while you turn knobs or follow the timeline. Long glide times make the strip lag behind the timeline.
- **Mix** blends between the unprocessed input (0 %) and RackMorph (100 %).
- **Output** sets the final level, from -24 to +12 dB.

> **Note:** RackMorph does not clip its output. Watch the meters on the right: they turn amber above -9 dB and red above -1 dB.

## OS (oversampling)

**Off**, **2x** (default) or **4x**, for the drive stage in the strip. Higher settings reduce aliasing at high drive, cost more processing power and add a little latency, which RackMorph reports to the host.

## Window size

Drag the corner at the bottom right to resize the window, between 755 × 480 and 2266 × 1440. The size is saved with your project.
