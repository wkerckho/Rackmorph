# The channel strip

The five panels edit the selected slot.

![The strip inspector: filter, EQ, output and mixer](images/05-inspector.png)

The signal runs through the filter, the EQ, the compressor, the drive, then width, mono bass and pan, and finally into the mixer. The **Input** knob in the [header bar](03-header-bar.md) sets the level going into all of it.

## Mono and stereo tracks

RackMorph runs on mono, mono to stereo, and stereo tracks. On a mono to stereo track the input feeds both sides, so **Pan** and the effects place it in the stereo field. With a mono output, **Width**, **Pan** and **Mono Bass** have no effect, and the stereo effects are summed to mono.

## Handling the controls

- Drag a knob up or down. Double-click it to return to its default.
- Click one of the two **Q** boxes above the LM and HM bands to step through 0.5, 0.7, 1, 1.4, 2, 2.8 and 4; drag it for values in between; double-click for 1.
- Every panel has an **ON / BYP** button that bypasses that section of this slot, and a **LOCK** button (see [Locks](07-timeline.md#locks)).

## Filter

The button on the left chooses the mode:

- **HP + LP**: a high-pass (**HPF**, 20 Hz to 2 kHz) and a low-pass (**LPF**, 500 Hz to 20 kHz), each with its own resonance (**HP Q**, **LP Q**) and slope (**12 dB** or **24 dB** per octave).
- **BANDPASS**: a band around **Center** (50 Hz to 8 kHz) with width set by **Q** (higher is narrower) and a 12 or 24 dB slope.

With **HPF** fully down or **LPF** fully up, the knob reads **Off** and that filter is out of the signal path.

The two modes have separate settings, and morphing between slots in different modes crossfades them.

## EQ

| Band | Type | Frequency | Gain |
| --- | --- | --- | --- |
| **LF** | low shelf or bell | 30 – 300 Hz | ±15 dB |
| **LM** | bell, with **Q** | 200 Hz – 2.5 kHz | ±15 dB |
| **HM** | bell, with **Q** | 800 Hz – 8 kHz | ±15 dB |
| **HF** | high shelf or bell | 3 – 16 kHz | ±15 dB |

The **SHELF** button above the LF band, and the one above the HF band, switch that band to a **BELL** with a fixed Q of 0.7. Both are shelves by default.

## Dynamics

A stereo-linked, feed-forward peak compressor with a 6 dB soft knee, between the EQ and the drive.

| Control | What it does |
| --- | --- |
| **Thresh** | Level above which the signal is reduced, -48 to 0 dB. At 0 dB the compressor is off (default). |
| **Ratio** | 1:1 to 20:1. |
| **Attack** | 0.1 to 100 ms. |
| **Release** | 10 ms to 1 s. |
| **SC HP** | High-pass on the sidechain, Off or 20 to 500 Hz: the compressor reacts less to what is below it, while the audio itself is not filtered. Drag to set, double-click for Off. |

With [Auto-Gain](03-header-bar.md#auto-gain) on, half of the reduction a full-scale signal would get is added back as make-up gain. Use the **Fader** to set the final level. The **GR** meter shows the gain reduction.

## Output

- **Type** of drive:
  - **Console**: a firm, rounded saturation with a little second harmonic.
  - **Tape**: a softer knee that loses some highs as you drive it.
  - **Tube**: asymmetric clipping, rich in even harmonics.
- **Drive**: the amount. At 0 % nothing is saturated.
- **LOW KEEP**: lowers the bass before the saturation and restores it afterwards, so the low end stays clean while mids and highs get the grit.
- **Width** (0 to 200 %): 0 % is mono, 100 % leaves the image unchanged.
- **Pan**: balance between left and right. The side you pan towards keeps its level and the other one fades out, so panning never makes anything louder.
- **Mono Bass** (Off, or 20 to 300 Hz): makes everything below this frequency mono, so you can widen a sound and keep its low end centred.

The three drive types are level-matched, so you can compare them without the loudest one winning.

## Mixer

The **Fader** is the level of the strip, from silence to +10 dB. Use it to match slots to each other. The other seven faders send to the [FX buses](06-fx-buses.md#the-bus-editor). All eight levels belong to the slot, so they morph with it.

To hear only the effects of a slot, pull the **Fader** down and set the send taps to **PRE**.

### Send taps

The chip under each send shows where that bus listens. Click it to choose:

| Chip | The bus receives |
| --- | --- |
| **IN** | the input, before anything |
| **FLT** | the signal after the filter |
| **EQ** | the signal after the EQ |
| **PRE** | the end of the strip, before the fader |
| **POST** | after the fader, so the effects follow its level (default) |

### Mute and solo

**M** mutes a fader's return and **S** solos it. They are for listening while you work, and they apply to every slot.

> **Warning:** Mute and solo are saved with the project. Switch them off before you bounce.
