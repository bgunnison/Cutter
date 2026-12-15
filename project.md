# Cutter VST3 specification

## Purpose

A tempo-synchronized amplitude effect that periodically mutes audio, with fades of mute level, mute time (duty), and mute rate (tremolo frequency) built into the plugin. It uses OverFilter as an infrastructure reference and is developed independently in `C:\projects\ableplugs\Cutter`.

## Agreed behavior

- Morph the chop waveform continuously from square to sine.
- Set mute level (attenuation depth) and mute time (duty cycle).
- Give level, duty, and rate independent start/end values and durations in bars.
- Sweep rate continuously between selected musical divisions, with continuous phase across audio blocks.
- Fade either value up or down by changing the endpoints.
- Retrigger checkbox off: run the fades once and hold their end settings.
- Retrigger checkbox on: repeat each fade at its own duration. Each lane has a small Ping-Pong checkbox, matching Retrigger's style, to alternate Start → End → Start with the duration applying to each direction.
- Transport starts Playback/Manual on play and arms MIDI Note mode; stop returns dry and rewinds all fades in every mode.
- MIDI Note starts all fades at each note-on on any of the 16 channels while playing. Every new note restarts them. The active note's note-off resets them to Start and returns dry until the next note. Zero-velocity note-ons act as releases. Overlapping older note-offs do not reset the newer note, matched by pitch/channel and host note ID when supplied. Fade durations remain in bars, and a note/count readout verifies receipt.
- The manual button retriggers while playing; MIDI Note requires an active note. Notes and button presses cannot run fades while stopped.
- The time section is labeled MUTE TIME; its parameter remains the muted portion of each chop cycle.
- No Max for Live. No MIDI clip inspection or note-length prediction.

## Infrastructure

Steinberg VST3 SDK 3.8 with C++17, CMake, native VSTGUI editor, distinct Debug/Release class IDs, shared OverFilter logo, Debug/Release build and deploy scripts, build metadata, release ZIP, and standalone DSP/VST3 behavior tests. V1 targets Windows x64, mono/stereo, and float/double audio.

## Version 0.4 choices

Level and duty fades are linear in percentage. Rate fades interpolate by frequency ratio between musical divisions. Each looping lane either resets or reverses according to its Ping-Pong checkbox. A 10 ms raised-cosine transition softens resets, explicit retriggers, and note-end returns to dry; Ping-Pong turnarounds are continuous. Fade bars follow the host time signature. Playback anchors the starting phase to the song grid; sweeps preserve phase across audio blocks and arrangement loops. MIDI Note waits for each new note and stops at the active note's end. Original fixed-rate states migrate with equal rate endpoints, older states default Ping-Pong off, and existing parameter/class IDs stay stable. No fade curve selector, clip reader, presets browser, or note-duration mapping is included.
