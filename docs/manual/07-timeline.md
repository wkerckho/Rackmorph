# Timeline and morphing

![The automation timeline with markers, nodes and the playhead](images/07-timeline.png)

The timeline is a single lane that follows the host's song position. Each block has the colour and number of the slot that is playing there. The text next to the title says which slot is active, or how far the current morph has come.

During a transition a curve runs from the top of the lane to the bottom. Below it is the colour of the slot you are leaving, above it the colour of the slot you are moving to, so the height of each colour shows how much of that slot you hear.

## Nodes

A node says: *from this moment, be this slot*. It is drawn as a vertical line with a dot.

| To | Do this |
| --- | --- |
| Add a node | Select a slot card, then double-click the lane. |
| Move it in time | Drag its line or dot. |
| Assign another slot, or Dry | Right-click its line or dot and choose. |
| Delete it | Right-click its line or dot, **Delete Node**. |
| Choose the transition to the next node | Right-click the coloured block after it. |

Before the first node you hear Dry (grey). After the last node its slot stays. With **Step**, a slot simply holds until the next node. To hold a slot and then morph away from it, place two nodes of that slot, one at the start and one where the change begins.

A project can hold 256 nodes.

## Transitions

A new node starts with **Step (Instant)**.

| Transition | Behaviour |
| --- | --- |
| **Step (Instant)** | Stays on this slot and switches at the next node, smoothed by **Glide**. |
| **Linear Blend** | Moves at a constant rate. |
| **Ramp Up** | Starts slowly and speeds up. |
| **Ease Out** | Starts fast and settles gently. |
| **S-Curve** | Gentle at both ends. |

## What happens during a morph

- Frequencies move on a logarithmic scale, so a sweep sounds even.
- Gains, Q, drive, compressor settings, width, mono bass, pan, fader and send levels move linearly.
- Switches (filter mode, slopes, LF and HF shape, drive type, Low Keep, send taps) crossfade instead of jumping.
- A bypassed slot or section counts as neutral.

When the transport starts, RackMorph clears old delay and reverb tails. When it starts, jumps or loops, the strip goes straight to the settings for the new position without gliding there.

## Locks

**LOCK** on a panel keeps that section fixed while everything else morphs. A locked section takes its values from the **active slot**, not from the timeline.

For example: the active slot is 01 and you lock the EQ. The timeline still moves filters, drive and sends through the slots, but the EQ stays that of slot 01.

The lock in the **Output** panel holds drive, type, Low Keep, width, mono bass and pan. The lock in the **Dynamics** panel holds the compressor. The lock in the **Mixer** panel holds all faders and send taps.

## Markers

Markers label the sections of your song. They do not affect the sound.

- Double-click the marker strip above the bar numbers to add one, or press **+ Marker** to add one at the playhead.
- Click a marker to rename it (up to 24 characters); right-click for **Rename** and **Delete**.

## View

- **SNAP**: **Free**, **1/4** or **1/2** of a beat, **1B** (one beat) or **4B** (four beats).
- **BARS**: show 4, 8, 16 or 32 bars.
- Scroll with the mouse wheel. During playback the view follows the playhead.
- **Reset** removes all nodes and markers and keeps your slots. Click it twice to confirm.
