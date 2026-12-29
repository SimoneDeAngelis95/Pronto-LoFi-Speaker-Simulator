# Audio and controls

Telephone models a rotary phone with a pressure-sensitive carbon microphone, linked compression and a resonant receiver. Megaphone uses fast compression, hard clipping and a resonant horn with three short reflections. Walkie-Talkie combines narrow-band filtering, fast compression and soft clipping. Only the selected engine processes audio in steady state. Mode changes use a 20 ms crossfade. If another mode is requested during a fade, the latest selection takes effect when the fade finishes.

## Controls

- Three modes: **Telefono**, **Walkie-Talkie** and **Megafono**.
- **Tone** shifts both Telephone cutoffs logarithmically over a 20 ms ramp. At 0%, 50% and 100%, the high-pass moves through 150, 300 and 600 Hz and the low-pass through 1,800, 3,400 and 6,000 Hz. A +4 dB bell (Q 1.2) follows both filters, moving from 1,000 through 1,500 to 2,250 Hz. The receiver adds fixed peaks at 890 Hz and 2,450 Hz and a dip at 1,280 Hz.
- **Degrade** simulates an aging telephone line. It narrows the band, adds hiss and short bursts of contact crackle, and introduces slow level fluctuations and short dropouts. At 0% the stage is bypassed. At higher settings the line can produce noise even during silence.
- **Drive** adds asymmetric saturation between the Telephone high-pass and low-pass filters. At 0%, the carbon microphone still adds a grainy texture that follows the voice. Drive changes use a 20 ms ramp with approximate level compensation.
- In **Megaphone**, Tone shifts the high-pass and low-pass filters (400 Hz and 5 kHz at 50%) and four horn bands (850 Hz, 1.4 kHz, 2.2 kHz and 3.6 kHz). Internal reflections at 0.7, 1.7 and 3.2 ms add comb filtering. The speaker adds level-dependent asymmetric saturation and a 1.74 kHz rattle on strong peaks, even at zero Degrade. Degrade simulates a torn diaphragm that rasps on strong low-mid sounds. At high settings sustained speech can excite a level-limited 2.68 kHz feedback tone that fades in pauses. Drive controls amplifier clipping independently.
- **Mix** blends dry and processed audio linearly from 0% to 100%. Width narrows the wet stereo signal before Mix in every mode.
- **Width** ranges from mono (0%) to original stereo (100%, default). Click or drag to see the percentage. Double-click to restore 100%.
- **Output** adjusts the final level in every mode (−24 to +12 dB). Mix, Width and Output use 20 ms ramps.
- In **Walkie-Talkie**, Tone shifts the radio band (350–3,000 Hz at the midpoint) and a 1,800 Hz presence peak. Drive controls soft clipping. Degrade adds signal fading, dropouts and static that rises as reception weakens, including during silence. Tone shifts the 24 dB/octave low-pass on the static from 1.62 to 2.73 kHz (2.1 kHz at the midpoint).
- **Squelch FX** adds an opening click and a closing noise burst with a final click. Detection follows the input level, with three sensitivity settings. LO, MID (default) and HI open at −24, −30 and −40 dB respectively and hold for 600, 400 and 200 ms below the release threshold. The closing burst simulates a fading FM carrier and a small speaker. It lasts about 240 ms and is independent of Degrade in both automatic and PTT modes. Switching FX off leaves the radio processing active.
- **PTT** selects manual Squelch FX in Walkie-Talkie mode. Hold the radio to trigger the opening click and light the red LED. Release it for the closing burst. Audio passes continuously. In your DAW, enable Squelch FX and Manual PTT, then automate PTT high for the duration of each transmission. The manual mode is saved, but the button recalls released. Select LO, MID or HI to resume automatic detection.
- Filmstrip knobs with fine adjustment, value popups and double-click reset.
- A resizable interface with a fixed 3:2 aspect ratio.
- Embedded graphics; no external asset installation required.

The Italian mode names are part of the interface design.

## Presets

Click the name beside the version to choose Init or one of twelve factory presets grouped by mode. The arrows cycle through the factory bank. An asterisk marks changes to the recalled sound. Mix and Output stay at their current settings, including when you select Init. The momentary PTT press is never stored in a preset.

Hosts that support JUCE programs can also select Init and the twelve read-only factory presets. User files remain in Pronto’s own menu. While a user preset is active, the host program index falls back to 0 without loading Init.

Use Save Preset or Load Preset to exchange .pronto files. Files saved in the default Pronto/Presets folder under the user application data directory appear in User Presets. The DAW session stores the sound independently of the preset file.
