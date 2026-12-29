#!/usr/bin/env bash
set -euo pipefail
version=$(awk '$1 == "VERSION" { print $2; exit }' CMakeLists.txt)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || exit 1
if [[ $GITHUB_EVENT_NAME == push ]]; then
    [[ "$GITHUB_REF" == "refs/tags/v$version" ]] || { echo "Expected v$version"; exit 1; }
    git merge-base --is-ancestor HEAD refs/remotes/origin/main || { echo "Commit outside main"; exit 1; }
fi
echo "version=$version" >> "$GITHUB_OUTPUT"
