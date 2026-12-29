# Parameter reference

## Slot parameters

Saved per slot; not available as host automation.

| Control | Range | Default |
| --- | --- | --- |
| Filter mode | HP + LP, Bandpass | HP + LP |
| HPF | 20 Hz (Off) – 2 kHz | Off |
| LPF | 500 Hz – 20 kHz (Off) | Off |
| HP Q, LP Q | 0.5 – 6 | 0.71 |
| Center (bandpass) | 50 Hz – 8 kHz | 1 kHz |
| Q (bandpass) | 0.3 – 8 | 0.7 |
| Slopes | 12, 24 dB/oct | 12 |
| LF Hz | 30 – 300 Hz | 80 Hz |
| LM Hz | 200 Hz – 2.5 kHz | 550 Hz |
| HM Hz | 800 Hz – 8 kHz | 2.6 kHz |
| HF Hz | 3 – 16 kHz | 10 kHz |
| LF, LM, HM, HF gain | -15 – +15 dB | 0 dB |
| LM Q, HM Q | 0.5 – 4 | 1 |
| Drive type | Console, Tape, Tube | Console |
| Drive | 0 – 100 % | 0 % |
| Low Keep | off, on | off |
| Width | 0 – 200 % | 100 % |
| Pan | L100 – R100 | centre |
| Mono Bass | Off, 20 – 300 Hz | Off |
| LF, HF shape | shelf, bell | shelf |
| Comp Thresh | -48 – 0 dB (0 = off) | 0 dB |
| Comp Ratio | 1:1 – 20:1 | 4:1 |
| Comp Attack | 0.1 – 100 ms | 20 ms |
| Comp Release | 10 ms – 1 s | 120 ms |
| Comp SC HP | Off, 20 – 500 Hz | Off |
| Fader | -inf, -60 – +10 dB | 0 dB |
| Sends (seven) | 0 – 100 % | 0 % |
| Send taps | IN, FLT, EQ, PRE, POST | POST |

## Global parameters

Available as host automation.

| Host name | Range | Default |
| --- | --- | --- |
| Active Slot | 0 (Dry) – 8 | 1 |
| Follow Timeline | off, on | on |
| Morph Glide | 0 – 2000 ms | 25 ms |
| Auto Gain | off, on | on |
| Master Mix | 0 – 100 % | 100 % |
| Input Gain | -24 – +24 dB | 0 dB |
| Output Gain | -24 – +12 dB | 0 dB |
| Oversampling | Off, 2x, 4x | 2x |
| Lock Filter, Lock EQ, Lock Dynamics, Lock Drive, Lock Stereo, Lock Sends | off, on | off |
| Mute and Solo for Out (the fader), Rev, Dly, Mod, Cmp, Grit, RevB, DlyB | off, on | off |

The **Output** panel's lock button sets **Lock Drive** and **Lock Stereo** together.

## Bus parameters

Available as host automation. Where A and B differ, both defaults are given.

| Bus | Control | Range | Default |
| --- | --- | --- | --- |
| Delay A / B | Voicing | Digital, Tape, BBD | Digital / Tape |
| | Sync | off, on | on |
| | Division | 1/32 – 1/1 | 1/8D / 1/4 |
| | Time | 1 – 2000 ms | 350 / 220 ms |
| | Feedback | 0 – 95 % | 42 / 30 % |
| | Low Cut | 20 – 1000 Hz | 100 Hz |
| | High Cut | 500 Hz – 20 kHz | 6 / 4.5 kHz |
| | Spread | 0 – 100 % | 100 / 40 % |
| | Mod | 0 – 100 % | 0 % |
| Reverb A / B | Mode | Room, Hall, Plate | Hall / Room |
| | Decay | 0.2 – 20 s | 2.5 / 0.9 s |
| | Pre-delay | 0 – 200 ms | 20 / 4 ms |
| | Size | 0 – 100 % | 62 / 40 % |
| | Damping | 0 – 100 % | 45 % |
| | Low Cut | 20 – 1000 Hz | off (20 Hz) |
| Modulation | Mode | six modes | Chorus |
| | Sync | off, on | off |
| | Rate | 0.05 – 10 Hz, or 1/32 – 1/1 | 0.8 Hz, 1/1 |
| | Depth | 0 – 100 % | 55 % |
| | Width, Feedback, Resonance or Shape | 0 – 100 % | 50 % |
| | Tone | -100 – +100 % | 0 |
| Crush Comp | Threshold | -48 – 0 dB | -22 dB |
| | Ratio | 1:1 – 20:1 | 6:1 |
| | Release | 10 – 500 ms | 80 ms |
| | Drive | 0 – 100 % | 0 % |
| | Output | -12 – +18 dB | 0 dB |
| Grit Bus | Flavor | Console, Tape, Tube, Diode | Console |
| | Drive | 0 – 100 % | 55 % |
| | Focus | -100 (lows) – +100 (highs) | 0 |
| | Tone | -100 (dark) – +100 (bright) | 0 |
