#!/bin/sh
# Point git at the tracked privacy hook. Run once after cloning.
set -e
cd "$(dirname "$0")/.."
git config core.hooksPath .githooks
echo "privacy hook installed: core.hooksPath=.githooks"
