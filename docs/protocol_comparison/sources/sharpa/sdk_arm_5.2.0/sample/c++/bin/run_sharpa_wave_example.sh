#!/bin/bash
set -e
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export LD_LIBRARY_PATH="$SCRIPT_DIR/../../../lib:${LD_LIBRARY_PATH:-}"
exec "$SCRIPT_DIR/sharpa_wave_example" "$@"
