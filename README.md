# PRONTO

**A lo-fi speaker simulator**

Put a singer on the other end of a rotary phone, turn a line of dialogue into a radio transmission, or send a drum loop through a battered megaphone.

![Pronto in Telefono mode with the Old Rotary preset](doc/images/pronto.png)

## Three ways to be heard

| Mode              | Sound                                                                                                   |
| ----------------- | ------------------------------------------------------------------------------------------------------- |
| **Telefono**      | A grainy carbon microphone and the hollow ring of an old handset. Turn up Degrade for a crackling line. |
| **Walkie-Talkie** | A tight radio voice with bursts of static as the signal fades.                                          |
| **Megafono**      | A punchy horn that starts to rattle when you push it.                                                   |

## Find your sound

Click the preset name in the bottom bar to explore **12 factory presets**. The arrows step through them while **Mix** and **Output** stay where you left them.

- **Tone** takes you from dark and muffled to bright and cutting.
- **Drive** adds grit. **Degrade** wears out the line, the radio signal or the speaker.
- **Width** narrows the effect all the way to mono. **Mix** blends it with the original sound.

For a backing vocal, try **Old Rotary** with **Mix** around 30%. You’ll hear the words clearly through the original vocal, with a little telephone grit underneath.

## Push to talk

Choose **Over and Out** and hold down the radio in the picture. You’ll hear a click as the red light comes on. Let go for the closing burst of static. Your audio keeps playing throughout.

For hands-free operation, turn on **Squelch FX** and choose **LO**, **MID** or **HI**. To time each transmission yourself, select **PTT** and automate it in your DAW.

## Save a favourite

Open the preset menu and choose **Save Preset**. Share the resulting `.pronto` file with a friend, or use **Load Preset** to bring it back.

## Formats

**Audio Unit (macOS) · VST3**

[Changelog](CHANGELOG.md) · [Build from source](doc/development.md) · [Audio and controls](doc/audio.md) · [Interface artwork](doc/interface.md)

## License

© 2026 Simone De Angelis. Pronto’s original code and artwork are released under [GPL-3.0-only](LICENSE). See the [JUCE licensing notes](doc/development.md#license) for redistribution.
