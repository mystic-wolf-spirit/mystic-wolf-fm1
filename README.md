<div align="center">

# 🐺 Mystic Wolf

**Play over living pixel landscapes on the M-VAVE FM-1**

Flutes · plucked strings · chants · drum circles · trippy synths

<img src="docs/hero.gif" width="732" alt="A wolf howls under northern lights, buffalo run at sunset, a spirit face pulses with the drums">

**[⬇ Download](../../releases)** · **[Play it](#play-it)** · **[Install](#install)**

Every white key fits the mood, so there are no wrong notes. Free and open source, by **Wolf Spirit**.

</div>

## 24 worlds on one knob

Turn PRESETS and the place, the time, your sound and the drums all change together.

<p align="center"><img src="docs/worlds.png" width="800" alt="All 24 worlds"></p>

## It's alive

| Call the wolf | Set off the herd | Dawn to spirit hour |
|:---:|:---:|:---:|
| <img src="docs/aurora.gif" width="240" alt="A rainbow wolf howls under northern lights"> | <img src="docs/buffalo.gif" width="240" alt="Rainbow buffalo run at sunset"> | <img src="docs/day.gif" width="240" alt="The light changes through eight times of day"> |
| Black keys are animals, thunder and drums | They run when you play them | ALGORITHM turns the sky |

| Walk through the spirit door | 28 sounds | Four loop layers |
|:---:|:---:|:---:|
| <img src="docs/spirit-door.gif" width="240" alt="A glowing spirit face in a spinning tunnel"> | <img src="docs/sounds.png" width="240" alt="The sound list"> | <img src="docs/loops.png" width="240" alt="The loops page"> |
| Two worlds are pure trance | Guitar, harp, thumb piano, flutes, chants | Stack a drone, chords, a melody and a chant |

*These pictures come straight from the firmware's own screen, recorded in the simulator.*

## Play it

<p align="center"><img src="docs/panel.png" width="640" alt="The FM-1 with Mystic Wolf, drawn"></p>

| Control | What it does | Press longer for a page (KNOB1 to KNOB4) |
|---|---|---|
| PRESETS | 24 worlds: place, time, sound and drums together | |
| SELECT / ALGORITHM | your sound (28) / the time of day | |
| KNOB1 to KNOB4 | speed, tone, trip, space | |
| PLAY / SEQ | start / next drum loop | SEQ: players, pump, swing, room |
| ARP | one key plays a chord, then ripples | ARP: chord type, strum, bass, what the keys play |
| GLO | the mood (the scale) | GLO: a second sound, fade in, fade out, width |
| LFO | nature on and off | LFO: animals' volume, smooth, how often, weather |
| ENV | a deep drone on and off | ENV: the 5 lowest keys play your own drone, and it stays on |
| REC | record a 4-bar loop; the next one goes on a new layer (4) | REC: layer, volume, on/off, octave. REC + white key 1 to 4: on, off |
| FX / SEL | drums / a flute that plays by itself, on and off | |
| HOME | a surprise world | |
| SAVE or HOME + white key | keep or open one of 16 journeys, loops included | |
| Black keys | wolf, pack, buffalo, eagle, owl, thunder, rattle, big drum; hold: freeze, melt, portal | |
| EDIT held | volumes, key and place. EDIT + REC erases the last layer. EDIT + HOME changes the picture style | |

## Install
Get `mysticwolf-8.0.fwsc` from [Releases](../../releases) and install it with [M-Flasher](https://github.com/jvitkauskas/m-flasher). **Make a full backup first:** saved journeys use a part of the memory that other firmwares use too. To leave, install any other firmware the same way, the official one included. At your own risk; not affiliated with M-VAVE.

## What is tested
All of version 8 runs in fm1-base's simulator, with button-by-button and random-press tests. It has been installed on a real FM-1 over version 7, where it starts and reports its version. Its maker has also switched away from Mystic Wolf and back on their own FM-1. Installing it straight over the official V15 has not been checked separately, so it is a beta.

## About the sounds
Inspired by wood flutes, drum circles and open country. Everything is made in code: nothing is sampled, the chants are made-up syllables, and no real song, ceremony or recording is imitated.

## Build it
Needs [fm1-base](https://github.com/charlesvestal/fm1-base) (commit 290bd39) and its toolchain, with `FM1B` set to its folder: `python3 $FM1B/tools/build.py app` (`--host` for the simulator, `--release 8.0` for a release). Sound: `app/eng.c`. Pictures: `app/scene.c`. Panel: `app/app.c`. Tests: `test/`. The browser version: `web/build.sh`.

## Whose work
- [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0); [felucca-bsp](https://github.com/hugelton/felucca-bsp) and Felucca by Leo Kuroshita (Hugelton Instruments); the open pi32v2 LLVM by tidelands.
- The drawn FM-1 in `web/` uses measures from [fm1-emu](https://github.com/joakimeriksson/fm1-emu) by Joakim Eriksson (`docs/fm1-emu-MIT.txt`). Font: Barlow Semi Condensed (`docs/Barlow-OFL.txt`).
- Written with Claude Code. Licence: MPL-2.0 (`LICENSE`).
