#!/bin/bash
# Compile the current checkout, then launch it as a standalone game window.
set -euo pipefail
project_dir="$(cd "$(dirname "$0")/.." && pwd)"
engine_dir="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}/Engine"
project="$project_dir/Glassline.uproject"
"$engine_dir/Build/BatchFiles/Mac/Build.sh" GlasslineEditor Mac Development -Project="$project" -WaitMutex
exec "$engine_dir/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$project" -game "$@"
