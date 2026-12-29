#!/usr/bin/env bash
set -euo pipefail
version=${1:?Pass the numeric version}
src=build/release/Pronto_artefacts/Release
root=$(mktemp -d)
mkdir -p dist
for pair in AU:Components:component VST3:VST3:vst3; do
    IFS=: read -r type folder ext <<< "$pair"
    bundle="$src/$type/Pronto.$ext"
    lipo "$bundle/Contents/MacOS/Pronto" -verify_arch arm64 x86_64
    test "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$bundle/Contents/Info.plist")" = "$version"
    ditto "$bundle" "$root/Library/Audio/Plug-Ins/$folder/Pronto.$ext"
done
pkgbuild --analyze --root "$root" build/components.plist
for index in 0 1; do
    /usr/libexec/PlistBuddy -c "Set :$index:BundleIsRelocatable false" build/components.plist
done
pkgbuild --root "$root" --component-plist build/components.plist --install-location / \
    --identifier com.simonedeangelis.pronto.pkg --version "$version" "dist/Pronto-$version-macOS.pkg"
pkgutil --payload-files "dist/Pronto-$version-macOS.pkg"
