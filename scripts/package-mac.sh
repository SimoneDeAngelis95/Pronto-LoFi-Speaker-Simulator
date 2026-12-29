#!/usr/bin/env bash
set -euo pipefail
version=${1:?Pass the numeric version}
src=build/release/Pronto_artefacts/Release
root=$(mktemp -d)
mkdir -p dist
for pair in AU:Components:component VST3:VST3:vst3; do
    IFS=: read -r type folder ext <<< "$pair"
    bundle="$src/$type/Pronto.$ext"
    archs=$(lipo -archs "$bundle/Contents/MacOS/Pronto")
    [[ " $archs " == *" arm64 "* && " $archs " == *" x86_64 "* ]] || exit 1
    test "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$bundle/Contents/Info.plist")" = "$version"
    ditto "$bundle" "$root/Library/Audio/Plug-Ins/$folder/Pronto.$ext"
done
pkgbuild --analyze --root "$root" build/components.plist
for index in 0 1; do
    plutil -replace "$index.BundleIsRelocatable" -bool NO build/components.plist
done
pkgbuild --root "$root" --component-plist build/components.plist --install-location / \
    --identifier com.simonedeangelis.pronto.pkg --version "$version" "dist/Pronto-$version-macOS.pkg"
pkgutil --payload-files "dist/Pronto-$version-macOS.pkg"
