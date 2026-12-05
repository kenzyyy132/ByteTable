#!/usr/bin/env bash
# GUI smoke test: build the GUI, run the automated walkthrough (gui/tour.c)
# and print one line per step.
#   bash tests/gui_tour.sh [OUTDIR] [WIDTHxHEIGHT]
# Screenshots are saved in OUTDIR (default /tmp/bytetable-tour).
# X11 backend on purpose: on Wayland a covered window stops repainting.
cd "$(dirname "$0")/.." || exit 1
out=${1:-/tmp/bytetable-tour}
make gui 2>&1 | grep -E "warning|error"
rm -rf "$out"
[ -n "$2" ] && export BYTETABLE_TOUR_SIZE="$2"
GDK_BACKEND=x11 BYTETABLE_TOUR="$out" timeout 180 ./build/bytetable-gui tests/fixtures/students.csv > "$out.log" 2>&1
code=$?
echo "exit=$code steps=$(grep -c '^\[tour\]' "$out.log") gtk_warnings=$(grep -ci warning "$out.log")"
grep '^\[tour\]' "$out.log"
exit $code
