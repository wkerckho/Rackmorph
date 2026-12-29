# Slots

A slot is one complete set of channel strip settings. There are eight, plus the neutral **Dry** strip (slot 0), which cannot be edited. All eight start out neutral.

![The eight slot cards](images/04-slot-cards.png)

## Reading a card

| Part | Meaning |
| --- | --- |
| Coloured dot | How much this slot is contributing right now. |
| Number and name | The slot and its name. |
| Curve | The frequency response of its filter and EQ. |
| **Drv** and **W** | Drive amount and stereo width. |
| Bars | Send levels: **D** and **d** are delay A and B, **R** and **r** reverb A and B, **M** modulation, **C** compressor, **S** grit. |
| Badge | The share of the slot in the current sound (for example `40%`), `BYP` when bypassed, otherwise the filter mode. |

A coloured border marks the slot that is shown in the inspector below.

## Card buttons

- **ON / BYP** bypasses the whole slot. Wherever the timeline or the active slot asks for a bypassed slot, you hear the Dry strip instead.
- **Speaker** switches to manual mode and makes this the active slot, so you hear it.
- **COPY** and **PASTE** copy the settings of one slot to another. The target keeps its own name, colour and bypass state. The clipboard is not saved with the project.

## Name and reset

The bar above the five panels shows the selected slot. Type in the box to rename it (up to 18 characters). **ON / BYP** bypasses the slot, like the button on the card.

**Reset Strip** returns all settings of the slot to neutral and removes its bypasses. The name and colour stay. There is no undo: **Reset Strip** and **PASTE** act immediately.
