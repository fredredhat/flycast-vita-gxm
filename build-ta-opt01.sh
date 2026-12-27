#!/usr/bin/env bash
# Compatibility entry point. Builds the checked-out revision.
set -eu
cd "$(dirname "$0")"
exec bash ./build-vita.sh "$@"
