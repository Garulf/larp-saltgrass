#!/usr/bin/env bash
# Draws the phone's page to build/preview.png. Fails when a line of text is too wide for its place.
set -euo pipefail
cd "$(dirname "$0")/.."
python3 tools/preview.py build/preview.html
browser=${CHROME:-$(ls -d ~/.cache/ms-playwright/chromium_headless_shell-*/chrome-headless-shell-linux64/chrome-headless-shell | tail -1)}
said=$(timeout 60 "$browser" --no-sandbox --disable-gpu --enable-logging=stderr --user-data-dir=build/chrome \
  --window-size=1250,725 --screenshot=build/preview.png build/preview.html 2>&1)
if grep 'too wide' <<<"$said"; then exit 1; fi
echo "build/preview.png"
