# Installation and quick start

## Installation

Download the archive for your system from the [releases page](https://github.com/wkerckho/Rackmorph/releases) and unpack it.

### Windows

Copy the `RackMorph.vst3` folder to `C:\Program Files\Common Files\VST3`, then let your DAW rescan its plug-ins. `RackMorph.exe` is the standalone application; put it anywhere.

### macOS

Copy the plug-ins to your user library:

| File | Destination |
| --- | --- |
| `RackMorph.vst3` | `~/Library/Audio/Plug-Ins/VST3` |
| `RackMorph.component` (Audio Unit) | `~/Library/Audio/Plug-Ins/Components` |

The builds are not notarised by Apple, so macOS blocks them until you clear the quarantine flag. Run this in Terminal after copying:

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/RackMorph.vst3 ~/Library/Audio/Plug-Ins/Components/RackMorph.component
```

For the standalone application, run the same command on `RackMorph.app`.

## Quick start

1. Insert RackMorph on a stereo track or bus, and loop a few bars of audio.
2. Slot **01** is selected. In the **Filter** panel, raise **HPF** to about 45 Hz; in the **Output** panel, turn **Drive** to 30 %.
3. Click the card of slot **02** to edit it. Press its **speaker button** so that you hear it.
4. In slot 02, switch the filter mode to **Bandpass** and raise the **Dly A** fader.
5. Switch **MANUAL SLOT** back to **TIMELINE ON** at the top.
6. Click the slot 1 card, then double-click the timeline at bar 1 and at bar 3. Click the slot 2 card and double-click at bar 4.
7. Press play. Slot 1 plays until bar 4, where it switches to slot 2.
8. Right-click the block between the last two nodes and try **Linear Blend** or **S-Curve**.

> **Note:** Clicking a slot card selects it for *editing*; it does not change what you hear. Use the speaker button to hear a slot, or let the timeline choose while the transport runs.
