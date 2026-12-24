# Pawnz: design

A pawn shop full of old electronics. Pick a gadget off the shelf and the track plays through it.
Sources, in order: impulse responses with a clear licence, then our own models, then a slot for anybody's own files.

## Signal flow

    in -> (mono or two channels) -> SIGNAL: the line, radio or codec the sound arrives by, dropouts, crush
       -> GADGET: amplifier and small loudspeaker at 2x (sag, breakup, torn cone, rattle) -> the gadget's impulse response
       -> hand / swing -> place noise -> COVER impulse -> MIC (distance, angle, impulse) + ROOM impulse (stereo)
       -> squash -> tone -> width -> level keeper -> mix -> output

An impulse response holds tone and ringing only. Breakup, static, dropouts and codecs are separate stages, because no impulse can hold them.

The level keeper brings every gadget to the loudness of what comes in (both ears of it: a loudness meter's and one that hardly hears
bass), up to 12 dB up and any way down, with a quicker one for single notes a housing booms on. So no program uses Output, and with
Mix at 0 the output is the input. Mix takes back what two like signals add up to. Volume is drive, not loudness.

## Impulses

`tools/irs.py` trims, resamples (44.1 kHz), levels and packs every impulse into `Content/pawnz.irs`; the worker thread resamples to the
host's rate. Recorded ones: "Conner's Impulse Response Library" (MIT, (c) 2022 Conner), fetched at a fixed commit by `tools/ir_source/fetch.py`.
Everything else is designed in `tools/irs.py` from resonances, a roll-off and a housing: no measurement of any product.
Looked at and not used: packs without a licence, CC BY-NC and share-alike microphone sets.

## Threads

- audio: everything in `pz_engine.h`; takes a finished `Rack` (all impulses in use) and gives the old one back. No host calls but the preset report.
- worker: reads files, builds racks, runs the file browser, writes the display's texts, reports display parameters.
