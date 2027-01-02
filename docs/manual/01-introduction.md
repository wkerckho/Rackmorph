# Introduction

RackMorph is a stereo effect that changes its sound over the course of a song without a stack of automation lanes.

You set up to eight complete channel strips, called **slots**, and then draw on one **timeline** which slot plays when and how it moves into the next: a hard switch, a linear blend or a curve. Every filter, EQ band, drive amount and effect send glides from one slot to the other together.

![RackMorph with a demo project: eight slot cards, the strip inspector and the timeline](images/01-overview.png)

## What is inside

Each slot is one channel strip:

- a **filter** (high-pass and low-pass, or band-pass),
- a four-band **EQ**,
- a **compressor**,
- **drive** with three characters, stereo width, mono bass and pan,
- a **mixer** with the channel fader and seven effect sends.

The seven effect buses are shared by all slots: two delays, two reverbs, a modulation unit, a parallel compressor and a parallel saturator.

## The idea in four steps

1. Shape a sound in slot 1, a different one in slot 2, and so on.
2. Audition each slot with its speaker button.
3. Double-click the timeline to place nodes: each node says *at this moment, be this slot*.
4. Right-click the block between two nodes to choose how one slot turns into the next.

## Formats and requirements

- **Windows** (64-bit): VST3 and a standalone application.
- **macOS** 10.15 or newer: VST3, Audio Unit and a standalone application.
- A host with stereo tracks. RackMorph has a stereo input and a stereo output only.
- The timeline needs a host that reports its transport position. The standalone application has no transport, so there you can set up and audition slots but the timeline does not run.

## Where things are explained

| You want to | Read |
| --- | --- |
| Install it and hear a first morph | [Installation and quick start](02-installation-and-quick-start.md#quick-start) |
| Know what a control does | [The channel strip](05-channel-strip.md#filter), [FX buses](06-fx-buses.md#the-bus-editor) |
| Draw movements | [Timeline and morphing](07-timeline.md#nodes) |
| Look up a range or default | [Parameter reference](10-reference.md#slot-parameters) |
