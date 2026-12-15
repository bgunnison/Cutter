# Cutter

Cutter is a Windows VST3 rhythmic mute / tremolo effect for Ableton Live. Its mute level, mute time (duty cycle), and mute rate (tremolo frequency) can each move from a start value to an end value over a duration in bars. A Retrigger checkbox repeats the fades, so long transitions do not require drawing Ableton automation.

The build uses the Steinberg VST3 SDK and VSTGUI foundation from the neighboring OverFilter project, including its shared animated logo. Cutter has its own DSP, parameter IDs, plugin identities, and editor.

## Download

[Download Cutter.vst3.zip for Windows x64](https://github.com/bgunnison/Cutter/releases/download/v0.4.0/Cutter.vst3.zip). See the [v0.4.0 release](https://github.com/bgunnison/Cutter/releases/tag/v0.4.0) for installation instructions and release notes.

## Controls

| Control | Behavior |
| --- | --- |
| Rate: SYNC / TIME | SYNC uses the existing tempo-synchronized note divisions. TIME uses a cycle duration of 10–16,000 milliseconds, independent of tempo. Each mode retains its own Start/End values. Fade durations remain in bars in both modes. |
| Rate: Start / End | In SYNC, choose divisions from 1/64 to eight whole notes, including selected triplet (`T`) and dotted (`D`) divisions. In TIME, enter milliseconds directly. Shorter cycles are faster. The sweep is continuous, with equal frequency ratios over equal parts of the fade. Equal endpoints give a constant rate. |
| Shape | Continuous morph from square (0%) to sine (100%). At 50% mute time, the sine endpoint is a complete sinusoid. Other mute-time values skew the sine's duty. |
| Mute Level: Start / End | Amount of attenuation: 0% leaves audio unchanged, 100% reaches silence at the waveform's peak. Swap the values to reverse the fade. |
| Mute Time: Start / End | Portion of each chop cycle muted, from 0% (always open) to 100% (always attenuated). At intermediate shapes, this sets the waveform's 50% crossings. |
| Level Fade / Time Fade / Rate Fade | Independent transitions lasting 0.25–64 bars, with decimal entry supported. Level and duty interpolate linearly; rate interpolates by frequency ratio. Equal start and end values make a lane constant. |
| Retrigger / loop fades | Off: each transition runs once and holds its end setting. On: each lane repeats at its own duration, using its Ping-Pong setting. |
| Ping-Pong checkbox (one per fade) | With Retrigger on: alternate Start → End → Start for that lane. One direction lasts the Fade duration; a round trip takes twice as long. Off: repeat Start → End with a smooth reset. With Retrigger off, run Start → End once. |
| Trigger Source | Playback, MIDI Note, or Play + Manual. Playback/Manual start on Play; MIDI Note waits for a note-on. Transport stop resets the effect in every mode. |
| TRIGGER | While playing, restarts all three fades with a short smooth gain transition. In MIDI Note mode a note must already be active. While stopped it does not start them. |
| Wet/Dry | Blends processed and dry audio. |
| Bypass | Returns dry audio while the fade clocks keep advancing. |

The editor is headed RHYTHMIC TREMOLO, with LEVEL, DUTY, and RATE sections. It shows the current waveform over four quarter notes in SYNC or four seconds in TIME (the start settings while stopped), three labeled fade progress bars, current level/duty/rate values, and activation status. The MIDI readout shows the last received note, a count, and whether retriggering is enabled, so routing can be checked independently of the sound. Help below the TRIGGER selector changes with the selected source: Playback/Manual explain activation and how to enable MIDI; MIDI Note shows Live's output choosers, monitoring, clip playback, and note-on/note-off behavior. Increasing the rate makes more cycles visible. Between named note divisions, the rate readout shows the continuously changing division. All editable controls are exposed as VST3 parameters. Sliders accept clicking/dragging, and numerical fields accept direct entry. Alt-click resets controls to their defaults.

## Fade activation

- **Transport:** stopping smoothly returns dry audio, rewinds all fades, and clears the active MIDI note. Notes and the TRIGGER button cannot run fades while stopped. The next Play restarts Playback/Manual modes and arms MIDI Note mode. If playback starts before valid musical timing arrives, activation waits for that timing. Constant SYNC rates in Playback mode realign to the grid on seeks/arrangement loops; TIME preserves its phase across musical seeks. Rate sweeps preserve oscillator phase across audio blocks and arrangement loops. Arrangement loops do not restart the fades themselves.
- **MIDI Note:** while transport plays, the effect remains dry until a positive-velocity note-on arrives on any of the 16 MIDI channels. That sample starts all three fades from their Start values and resets chop phase. Every new note-on restarts all three fades, including their Ping-Pong direction. The active note's note-off resets all fades to Start, smoothly returns dry, and waits for the next note. A zero-velocity note-on acts as note-off. Note pitch/velocity do not set fade values or duration: durations remain in bars. Retrigger/Ping-Pong can loop only while the note remains active.
- **Overlapping notes:** the newest note owns the fades. Earlier notes ending do not reset a newer note. Releases match pitch/channel and the VST3 note ID when provided by the host. With no note IDs, releases match pitch/channel.
- **Play + Manual:** playback starts the effect; the TRIGGER button or its automated rising edge can restart it while playing. MIDI notes are reported in the readout but do not control the fades.
- **Retrigger** controls repetition after activation; it is separate from the trigger source. Each fade repeats independently and its Ping-Pong checkbox chooses whether it reverses direction or resets. Turning Retrigger off after the first duration has elapsed holds the end settings.

Bar lengths use the host's time signature, so a bar is three quarter notes in 3/4 and three-and-a-half quarter notes in 7/8. Tempo changes adjust elapsed musical time without restarting a fade. A stop suspends modulation in every source mode; it passes the original audio rather than muting the track.

No Max for Live device or companion is used. Cutter does not inspect MIDI clips or attempt to predict live note lengths.

## Try it in Ableton Live

1. Run `build.bat`, then `deploy.bat`. Deployment installs Release and Debug into `C:\ProgramData\vstplugins`, matching OverFilter's custom VST3 location. Ensure Live scans that folder as a VST3 custom folder, then rescan plugins.
2. Add **VirtualRobot → Cutter** to an audio track and select **Playback**.
3. Choose Rate Start and End `1/8`, Shape `0%`, Level Start `0%`, Level End `100%`, and Level Fade `8` bars. Leave both Mute Time values at `50%`.
4. Start playback. The chopping fades in over eight bars. Enable **Retrigger** to repeat the fade.
5. For a time fade, set Mute Time Start `10%`, End `80%`, and Time Fade `4` bars. It can run in the opposite direction to the level fade.
6. For an accelerating tremolo, set Rate Start `1/1`, End `1/16`, and Rate Fade `8` bars. Swap the endpoints to slow down. Level, duty, and rate can all fade at different durations.
7. For back-and-forth motion, enable **Retrigger**, then check **Ping-Pong** on any combination of level, duty, and rate. A Rate Fade of `4` bars takes four bars from Start to End, then four bars back.
8. To trigger from MIDI, select **MIDI Note**, create a separate MIDI track without an instrument, and set its **MIDI To** upper chooser to the track containing Cutter and the lower chooser to **Cutter**. Put trigger notes in a clip on this track. For live keyboard input, arm it with Monitor Auto or select Monitor In. Start playback: each note starts/restarts the fades, and its release resets them. Verify that Cutter's MIDI note/count readout changes.

### MIDI routing check

Cutter is an audio effect. Notes feeding a synth earlier on the same track are converted to audio by that instrument; Live does not automatically pass that original MIDI on to later audio effects. A separate direct MIDI route to the Cutter device is needed. See [Live signal flow](https://www.ableton.com/en/manual/live-concepts/#the-mixer) and [routing](https://www.ableton.com/en/manual/routing-and-i-o/).

For example, with **GX-80 → Cutter** on track 1, route a separate MIDI track to **MIDI To → 1-GX-80 → 1-Cutter**. The lower chooser must target Cutter itself; **Track In** feeds the instrument instead. Live exposes Cutter's 16 MIDI channels as **1-Cutter** through **16-Cutter**; any channel works. Copy the instrument's note clip to the trigger track if both should follow the same notes, and launch both clips together. With **MIDI Note** selected and transport playing, Cutter's received-note count should increase, its status should show **Fading** during notes, and note release should return it to **Waiting for MIDI note**.

Release appears as **Cutter** and Debug as **Debug Cutter**, with distinct class IDs so both can coexist. Close plugin instances before deploying replacement binaries.

## Build and package

Requires Windows x64, Visual Studio 2022 C++ tools, CMake 3.25+, and a Steinberg VST3 SDK checkout with VSTGUI.

```bat
set VST3_SDK_ROOT=C:\projects\ableplugs\vst3sdk
build.bat
```

The script builds and tests Debug and Release. Each build bundle is `build\VST3\<config>\Cutter.vst3`; Debug uses a distinct plugin name and class IDs. `deploy.bat` installs Debug as `DebugCutter.vst3`, renaming its internal binary to match. It checks that both builds exist before changing the installed copies. `release.bat` writes `Cutter.vst3.zip` from the Release bundle.

To regenerate the editable VSTGUI layout after changing its generator:

```bat
python tools\generate_ui.py
```

## Audio and verification

Mono and stereo, 32-bit and 64-bit floating-point processing, linked channel gain, no tail, and zero reported latency. Fade-loop boundaries and explicit retriggers use a 10 ms raised-cosine gain transition from the last audible gain, reducing the reset click. A separate 1 ms gain slew preserves the intentionally sharp square chop while softening its edges. Both can reach true silence and require no audio lookahead. Rate sweeps integrate oscillator phase instead of recalculating it at every host block. Processing uses fixed-size storage with no allocations or locks in Cutter's audio path.

The host must provide valid tempo, time signature, and musical position. If timing is unavailable, Cutter passes dry audio, freezes the fade clocks, and displays **Host timing unavailable**. It does not invent a tempo or meter.

The saved state is versioned and validated before being applied. Version 0.5 adds the rate mode and TIME endpoints; all earlier states open in SYNC. It loads all earlier formats: original fixed-rate states use equal rate endpoints, and pre-Ping-Pong states load with Ping-Pong disabled. Existing parameter IDs and plugin class IDs are unchanged. Parameter values are saved; active MIDI notes/activity, the momentary trigger, transport phase, and elapsed fade progress are not. Reloading a set starts Playback/Manual on the next playback run; MIDI Note waits for a new note-on.

Behavior tests exercise waveform/duty/morph, independent level/duty/rate fades and Ping-Pong directions, one-shot endpoints, looping, transport start/stop in every mode (including invalid timing), tempo/meter changes, TIME frequency independence from tempo/seeks, millisecond sweeps/loops/MIDI resets, phase consistency across block sizes, reset gain continuity, state migration/integrity, channel-16 MIDI starts/restarts/releases at exact sample offsets, overlapping note IDs, zero-velocity releases, receipt meters, automation, silence flags, and both sample formats. Steinberg's validator can be run separately against each bundle. Host-specific routing and playback should also be auditioned in Live.
