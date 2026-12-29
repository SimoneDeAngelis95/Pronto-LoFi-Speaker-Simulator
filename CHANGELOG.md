# Changelog

## Unreleased

### Added

- Three lo-fi speaker models for mono and stereo tracks, available as VST3 and Audio Unit (macOS).
- **Telefono** recreates a rotary handset with a grainy carbon microphone, line crackle and dropouts.
- **Walkie-Talkie** adds radio static and squelch with three sensitivity settings and automatable push-to-talk.
- **Megafono** combines horn resonance, speaker rattle and feedback.
- Tone, Drive, Degrade, Mix, Width and Output controls in a resizable interface.
- Twelve factory presets, an Init program and support for sharing custom `.pronto` files.

### Fixed

- Squelch and push-to-talk switches report consistent on/off values when a host sends fractional automation values or restores a session.

### Changed

- Builds now include plug-in formats only. The standalone app has been removed from the build targets.
