# The channel strip

The four panels edit the selected slot.

![The strip inspector: filter, EQ, output and mixer](images/05-inspector.png)

The signal runs through the filter, the EQ, the drive, then trim, width and pan, and finally into the mixer.

## Handling the controls

- Drag a knob up or down. Double-click it to return to its default.
- Click a **LM Q** or **HM Q** box to step through 0.5, 0.7, 1, 1.4, 2, 2.8 and 4; drag it for values in between; double-click for 1.
- Every panel has an **ON / BYP** button that bypasses that section of this slot, and a **LOCK** button (see [Locks](07-timeline.md#locks)).

## Filter

The button on the left chooses the mode:

- **HP + LP**: a high-pass (**HPF**, 20 Hz to 2 kHz) and a low-pass (**LPF**, 500 Hz to 20 kHz), each with its own resonance (**HP Q**, **LP Q**) and slope (**12 dB** or **24 dB** per octave).
- **BANDPASS**: a band around **Center** (50 Hz to 8 kHz) with width set by **Q** (higher is narrower) and a 12 or 24 dB slope.

The two modes have separate settings, and morphing between slots in different modes crossfades them.

## EQ

| Band | Type | Frequency | Gain |
| --- | --- | --- | --- |
| **LF** | low shelf | 30 – 300 Hz | ±15 dB |
| **LM** | bell, with **LM Q** | 200 Hz – 2.5 kHz | ±15 dB |
| **HM** | bell, with **HM Q** | 800 Hz – 8 kHz | ±15 dB |
| **HF** | high shelf | 3 – 16 kHz | ±15 dB |

## Output

- **Type** of drive:
  - **Console**: a firm, rounded saturation with a little second harmonic.
  - **Tape**: a softer knee that loses some highs as you drive it.
  - **Tube**: asymmetric clipping, rich in even harmonics.
- **Drive**: the amount. At 0 % nothing is saturated.
- **LOW KEEP**: lowers the bass before the saturation and restores it afterwards, so the low end stays clean while mids and highs get the grit.
- **Width** (0 to 200 %): 0 % is mono, 100 % leaves the image unchanged.
- **Pan**: balance between left and right.
- **Trim** (±12 dB): the level of this slot. Use it to match slots to each other.

The three drive types are level-matched, so you can compare them without the loudest one winning.

## Mixer

The **Out** fader is the direct signal of the strip. The other seven faders send to the [FX buses](06-fx-buses.md#the-bus-editor). All eight levels belong to the slot, so they morph with it.

Turn **Out** down to hear only the effects of a slot.

### Send taps

The chip under each send shows where that bus listens. Click it to choose:

| Chip | The bus receives |
| --- | --- |
| **IN** | the input, before anything |
| **FLT** | the signal after the filter |
| **EQ** | the signal after the EQ |
| **OUT** | the end of the strip, after drive, trim, width and pan (default) |

### Mute and solo

**M** mutes a fader's return and **S** solos it. They are for listening while you work, and they apply to every slot.

> **Warning:** Mute and solo are saved with the project. Switch them off before you bounce.
