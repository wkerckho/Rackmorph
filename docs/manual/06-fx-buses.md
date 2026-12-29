# FX buses

The seven buses run in parallel with the strip. **Their settings are global**: a slot decides how much it sends to a bus, not how the bus sounds. When the strip moves to a slot with lower sends, the tails that are already in the delays and reverbs ring out.

## The bus editor

Click **Edit** in the Mixer panel. Choose a bus on the left. The fader on the right is the send level of the selected slot, with that bus's mute and solo, so you can audition while you adjust. Click **CLOSE**, or outside the window, to return.

![The bus editor showing Delay A](images/06-fx-delay.png)

## Delay A and Delay B

Two identical delays. The sends are summed to mono before they enter the delay.

| Control | What it does |
| --- | --- |
| **Voicing** | **Digital** (clean), **Tape** (darker, saturating, slight wow) or **BBD** (darkest, bucket-brigade style). |
| **SYNC** | Follow the host tempo (**Division**) or use a free **Time** (1 ms to 2 s). |
| **Division** | 1/32 to 1/1; `D` is dotted, `T` is triplet. |
| **Feedback** | 0 to 95 %. |
| **Low Cut**, **High Cut** | Filters inside the feedback loop, so each repeat gets thinner or darker. |
| **Spread** | From mono, through a stereo offset, to ping-pong. |
| **Mod** | Wow and flutter. |

## Reverb A and Reverb B

Two identical algorithmic reverbs.

| Control | What it does |
| --- | --- |
| **Mode** | **Room** (small and dense), **Hall** (large, slow to build) or **Plate** (bright and diffuse). |
| **Decay** | Time for the tail to drop by 60 dB, 0.2 to 20 s. |
| **Pre-delay** | Gap before the reverb starts, 0 to 200 ms. |
| **Size** | Size of the space. |
| **Damping** | How quickly the highs die away. |
| **Low Cut** | Removes lows from what enters the reverb. |

## Modulation

| Control | What it does |
| --- | --- |
| **Mode** | **Chorus**, **Flanger**, **Phaser**, **Vibrato**, **Tremolo** or **Auto-Pan**. |
| **SYNC** | Set **Rate** as a note division instead of in Hz. |
| **Depth** | How far the modulation swings. |
| Second knob | Depends on the mode: **Width** (chorus, vibrato), **Feedback** (flanger), **Resonance** (phaser), **Shape**, sine to square (tremolo, auto-pan). |
| **Tone** | Darkens or brightens the effect. |

> **Tip:** Tremolo and auto-pan are made to work with the direct signal: with the **Fader** at 0 dB and **Mod** at 100 %, the sum is the fully modulated sound.

## Crush Comp

A parallel compressor, stereo-linked, with a fixed 3 ms attack and a soft knee. Blend it under the direct signal for density.

![The bus editor showing Crush Comp and its gain reduction meter](images/06-fx-comp.png)

**Threshold**, **Ratio** and **Release** set the compression; **Drive** adds the harmonics of compressor hardware and With [Auto-Gain](03-header-bar.md#auto-gain) on, make-up gain for the threshold and ratio is added automatically; **Output** trims the level on top of that. The meter shows the gain reduction.

## Grit Bus

A parallel saturator.

| Control | What it does |
| --- | --- |
| **Flavor** | **Console**, **Tape**, **Tube** or **Diode** (the harshest). |
| **Drive** | Amount of saturation. The level is compensated, so more drive means more density. |
| **Focus** | Which part of the spectrum is driven: towards **Lows**, **Full** range, or towards **Highs**. |
| **Tone** | Tilts the result darker or brighter. |
