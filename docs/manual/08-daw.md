# Working with your DAW

## What is saved

Your DAW project stores everything: the eight slots with their names, the nodes, the markers, the bus settings, the header controls, the view and the window size. There are no separate preset files.

## Automation and controller mapping

The [global parameters](10-reference.md#global-parameters) can be automated and mapped to a controller. **The settings inside a slot cannot**: you shape them in the slots and move between them with the timeline or with **Active Slot**.

To sequence slots from your DAW instead of the timeline, switch to **MANUAL SLOT** and automate **Active Slot** (0 is Dry, 1 to 8 are the slots). **Glide** smooths the changes.

## Tempo and time signature

Synced delays and modulation follow the host tempo. The bar lines of the timeline follow the host's time signature. Nodes are stored in beats (quarter notes), so they stay with the music when you change the tempo.

## Latency and tails

With oversampling on, RackMorph reports a short latency that hosts compensate, and the dry path of **Mix** is aligned to it. It reports a tail of six seconds; with a very long reverb decay or high delay feedback, extend your bounce by hand.

## CPU

There is only ever one channel strip running, however many slots you use, so more slots cost no extra processing power. To save some, set **OS** to **Off**.
