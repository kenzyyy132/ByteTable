#!/usr/bin/env bash
# GUI smoke test: build the GUI, run the automated walkthrough (gui/tour.c)
# and print one line per step.
#   bash tests/gui_tour.sh [OUTDIR] [WIDTHxHEIGHT]
# Screenshots are saved in OUTDIR (default /tmp/bytetable-tour).
# X11 backend on purpose: on Wayland a covered window stops repainting.
cd "$(dirname "$0")/.." || exit 1
out=${1:-/tmp/bytetable-tour}
# OUTDIR is emptied before every run. Only an empty folder or one this script
# made itself (it holds the marker file) may be emptied: a mistyped OUTDIR such
# as $HOME is refused before anything is built or deleted.
marker=.bytetable-tour
if [ -L "$out" ] || { [ -e "$out" ] && { [ ! -d "$out" ] ||
        { [ ! -f "$out/$marker" ] && [ -n "$(ls -A "$out")" ]; }; }; }; then
    echo "Refusing to use $out: it is not an empty folder or a folder made by this script."
    exit 2
fi
# Stop if the build fails: otherwise an old binary would be tested.
if ! build_log=$(make gui 2>&1); then
    echo "GUI build failed:"
    echo "$build_log" | grep -E "warning|error"
    exit 1
fi
echo "$build_log" | grep -E "warning|error"
rm -rf -- "$out"
mkdir -p -- "$out" && : > "$out/$marker" || exit 1
[ -n "$2" ] && export BYTETABLE_TOUR_SIZE="$2"
GDK_BACKEND=x11 BYTETABLE_TOUR="$out" timeout 180 ./build/bytetable-gui tests/fixtures/students.csv > "$out.log" 2>&1
code=$?
fails=$(grep -c '^\[check\].* FAIL ' "$out.log")
echo "exit=$code steps=$(grep -c '^\[tour\] [0-9]' "$out.log") checks=$(grep -c '^\[check\]' "$out.log") failed=$fails gtk_warnings=$(grep -ci warning "$out.log")"
grep -E '^\[(tour|check)\]' "$out.log"
[ "$fails" -eq 0 ] || exit 1
[ "$(grep -ci warning "$out.log")" -eq 0 ] || { echo "GTK printed warnings"; exit 1; }
exit $code
