# Timeline and morphing

![The automation timeline with markers, nodes and the playhead](images/07-timeline.png)

The timeline has nine rows: **DRY** at the bottom and slots **S1** to **S8** above it. It follows the host's song position. The text next to the title says which slot is active, or how far the current morph has come.

## Nodes

A node says: *at this moment, be this slot*.

| To | Do this |
| --- | --- |
| Add a node | Double-click a row. |
| Move it in time or to another slot | Drag it. |
| Assign a slot | Right-click the node and choose. |
| Delete it | Right-click the node, **Delete Node**. |
| Choose the transition | Right-click the line between two nodes. |

Before the first node you hear Dry. After the last node its slot stays. To keep a slot unchanged for a while, place two nodes of that slot, one at the start and one where the change begins.

A project can hold 256 nodes.

## Transitions

A new node starts with **Linear Blend** towards the next one.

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
