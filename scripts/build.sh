#!/usr/bin/env bash
set -euo pipefail
args=(-DPRONTO_INSTALL_LOCAL=OFF -DPRONTO_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release)
case "$(uname -s)" in
  Darwin) args+=(-G Xcode "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0) ;;
  MINGW*|MSYS*) args+=(-G "Visual Studio 17 2022" -A x64) ;;
  *) echo "Use macOS or Git Bash on Windows" >&2; exit 1 ;;
esac
cmake -S . -B build/release "${args[@]}" "$@"
cmake --build build/release --config Release --parallel 3
ctest --test-dir build/release -C Release --output-on-failure
