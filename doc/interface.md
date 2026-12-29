# Interface artwork

The interface uses a 1536 × 1024 reference canvas. See [layout.json](layout.json) for the reference coordinates. The editor scales them uniformly. The default window is 960 × 640. The bounds in [PluginEditor.cpp](../Source/PluginEditor.cpp) determine the live layout.

Artwork lives in [Assets](../Assets/).

- `Backgrounds/`: three panels with fixed labels, scales, logo and device illustrations.
- `Filmstrips/knob-256-128.png`: 128 vertical frames, each 256 × 256, for Tone, Drive and Degrade.
- `Filmstrips/knob-192-128.png`: 128 vertical frames, each 192 × 192, for Mix and Output.
- `Buttons/`: mode-selection overlays and active/inactive Squelch FX button faces.

A knob's frame index is `round(normalisedValue * 127)`. The source rectangle is `(0, frameIndex * frameSize, frameSize, frameSize)`. Rotation covers 270 degrees, from lower-left to lower-right.

The mode overlay changes with the selected background. Squelch FX is a single boolean parameter. Its controls are visible only in Walkie-Talkie mode. Its recessed frame is part of that mode's background.

Assets are embedded by the `ProntoAssets` CMake target. See the repository's [license](../LICENSE).
