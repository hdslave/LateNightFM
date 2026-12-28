#!/bin/sh
# Profile complete CLAP process calls in the MPC image. Include the small host loop.
set -eu
cd "$(dirname "$0")/.."
if [ "${1:-}" != --inside ]; then
    LATENIGHTFM_IMAGE=melodee-profiler exec ./build.sh bench
fi
count() {
    valgrind --tool=callgrind --callgrind-out-file=/dev/null --log-file="build/callgrind-$1-$2.log" \
        build/host build/LateNightFM.clap bench "$1" "$2"
    awk '/I +refs:/ { gsub(/,/, "", $NF); print $NF; ok=1 } END { if (!ok) exit 1 }' "build/callgrind-$1-$2.log"
}
for scene in idle bass eight steal edit; do
    base=$(count "$scene" 0)
    run=$(count "$scene" 768)
    awk -v scene="$scene" -v a="$base" -v b="$run" 'BEGIN {
        if (b<=a) exit 1
        printf "%-6s  %8.0f guest instructions per 128 frames at 48 kHz\n",scene,(b-a)/768
    }'
done
