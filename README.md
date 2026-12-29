# PRONTO

**A lo-fi speaker simulator**

Put a singer on the other end of a rotary phone, turn a line of dialogue into a radio transmission, or send a drum loop through a battered megaphone.

![Pronto in Telefono mode with the Old Rotary preset](doc/images/pronto.png)

[Installation](#installation) · [Factory presets](#find-your-sound) · [Changelog](CHANGELOG.md)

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

## Installation

Close your DAW and download the installer for your system from [Pronto Releases](https://github.com/SimoneDeAngelis95/Pronto-LoFi-Speaker-Simulator/releases). Choose the installer under **Assets**. The source archives are for developers.

Both installers are **unsigned**. The Mac package is also **not notarized**. Only proceed if you trust the source. If your system reports malware or a damaged file, stop.

### macOS 12 or later · Apple Silicon and Intel

1. Open `Pronto-1.0.0-macOS.pkg` and follow the installer. It installs both Audio Unit and VST3.
2. If macOS cannot verify the developer, review [Apple’s security guidance](https://support.apple.com/en-us/102445). On recent versions of macOS, **Open Anyway** may be available in **System Settings → Privacy & Security** after the first attempt.
3. Reopen your DAW and search for **Pronto** under audio effects. In Logic Pro, choose **Audio Units → Simone De Angelis → Pronto**.

### Windows · x64

1. Run `Pronto-1.0.0-Windows-x64.exe` and follow the installer. Windows may show an unknown publisher warning. Check the download source before approving installation.
2. Reopen your DAW and search for **Pronto** in the VST3 effects list.

If Pronto is missing, rescan plug-ins in your DAW. The installers use the standard system folders.

| Format | Location |
| --- | --- |
| macOS AU | `/Library/Audio/Plug-Ins/Components/Pronto.component` |
| macOS VST3 | `/Library/Audio/Plug-Ins/VST3/Pronto.vst3` |
| Windows VST3 | `C:\Program Files\Common Files\VST3\Pronto.vst3` |

Pronto runs inside your DAW. To get started, insert it on a vocal or drum track and try **Old Rotary**.

[Changelog](CHANGELOG.md) · [Build from source](doc/development.md) · [Audio and controls](doc/audio.md) · [Interface artwork](doc/interface.md)

## License

© 2026 Simone De Angelis. Pronto’s original code and artwork are released under [GPL-3.0-only](LICENSE). See the [JUCE licensing notes](doc/development.md#license) for redistribution.
