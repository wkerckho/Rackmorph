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

**DRY** switches to manual mode and selects the neutral strip: no filtering, EQ, drive or sends. The [master Mix and Output](#glide-mix-and-output) still apply.

## Auto-Gain

With **AUTO-GAIN** on, RackMorph lowers the level of a strip when its EQ boosts or its drive make it louder, and raises it when EQ cuts make it quieter. The correction stays between -12 and +6 dB. It is an estimate from the settings, not a loudness measurement; use **Trim** to fine-tune a slot.

## Glide, Mix and Output

- **Glide** (0 ms to 2 s, default 25 ms) is the time constant with which the strip moves to new settings. It softens hard switches between slots and also applies while you turn knobs or follow the timeline. Long glide times make the strip lag behind the timeline.
- **Mix** blends between the unprocessed input (0 %) and RackMorph (100 %).
- **Output** sets the final level, from -24 to +12 dB.

> **Warning:** The output is clipped at 0 dBFS. Watch the meters on the right: they turn amber above -9 dB and red above -1 dB.

## OS (oversampling)

**Off**, **2x** (default) or **4x**, for the drive stage in the strip. Higher settings reduce aliasing at high drive, cost more processing power and add a little latency, which RackMorph reports to the host.

## Window size

Drag the corner at the bottom right to resize the window, between 640 × 480 and 1920 × 1440. The size is saved with your project.
