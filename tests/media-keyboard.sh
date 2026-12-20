#!/bin/sh
# Run with xvfb-run -a dbus-run-session -- ./tests/media-keyboard.sh
set -eu
build=${1:-.build/executive}
work=$(mktemp -d)
if [ "${GRID_TEST_AMBER:-0}" = 1 ]; then
    set -- --amber
else
    set --
fi
app=
bus=
cleanup() {
    for pid in "$app" "$bus"; do
        if [ -n "$pid" ]; then
            kill "$pid" 2>/dev/null || true
            wait "$pid" 2>/dev/null || true
        fi
    done
    rm -rf "$work"
}
trap cleanup EXIT
export DBUS_SYSTEM_BUS_ADDRESS="${DBUS_SESSION_BUS_ADDRESS:?Run under dbus-run-session}"
export GRID_COMPASS_ASSETS="$PWD/overlay/usr/share/gridos/compass-gtk"
export GTK_A11Y=none NO_AT_BRIDGE=1 GDK_BACKEND=x11 GTK_USE_PORTAL=0
/usr/bin/python3 tests/fake-udisks.py "$work/ready" "$work/unexpected" &
bus=$!

wait_for_file() {
    for attempt in 1 2 3 4 5 6 7 8 9 10; do
        [ ! -e "$1" ] || return 0
        sleep .2
    done
    return 1
}

window_named() {
    timeout 8 xdotool search --sync --onlyvisible --name "$1" | head -n 1
}

verify_amber() {
    image="$work/media-$backend-$2.png"
    magick import -window "$1" "$image"
    test "$(magick "$image" -channel B -separate +channel -format '%[fx:maxima]' info:)" = 0 || {
        cp "$image" "${GRID_TEST_ARTIFACTS:-.build}/"
        echo "GTK $backend $2 contains colors outside the amber palette" >&2
        exit 1
    }
}

wait_for_file "$work/ready"
for backend in 3 4; do
    "$build/grid-compass-gtk$backend" --menu "$@" >"$work/log" 2>&1 &
    app=$!
    compass=$(window_named "^GRiD Compass .* GTK $backend$")
    test -n "$compass"
    xdotool windowfocus --sync "$compass"
    xdotool key Down Return
    for operation in Initialize Duplicate; do
        xdotool key ctrl+a
        xdotool type "$operation"
        xdotool key Return Return
        media=$(window_named "^$operation Media$")
        test -n "$media"
        sleep .5
        if [ "${GRID_TEST_AMBER:-0}" = 1 ]; then
            verify_amber "$media" "$operation"
        fi
        xdotool windowfocus --sync "$media"
        if [ "$backend" = 3 ]; then
            xdotool key Down
        else
            xdotool key space Down Return
        fi
        # Initialize has a filesystem selector between the device and action.
        if [ "$operation" = Initialize ]; then
            xdotool key Tab
        fi
        xdotool key Tab space
        sleep .5
        if [ "$operation" = Duplicate ]; then
            dialog=$(window_named '^Save media image$')
        else
            dialog=$(xdotool search --onlyvisible --pid "$app" | tail -n 1)
        fi
        if [ -z "$dialog" ]; then
            cat "$work/log" >&2
            xdotool search --onlyvisible --name . getwindowname %@ >&2 || true
            exit 1
        fi
        test "$dialog" != "$compass"
        test "$dialog" != "$media"
        if [ "${GRID_TEST_AMBER:-0}" = 1 ] && [ "$operation" = Initialize ]; then
            verify_amber "$dialog" Confirmation
        fi
        xdotool windowfocus --sync "$dialog"
        xdotool key Escape
        sleep .4
        xdotool windowfocus --sync "$media"
        xdotool key Escape
        sleep .3
        if xdotool search --onlyvisible --name "^$operation Media$" >/dev/null; then
            echo "$operation Media did not close after cancellation on GTK $backend" >&2
            exit 1
        fi
        xdotool windowfocus --sync "$compass"
    done
    test ! -e "$work/unexpected"
    if grep -E 'CRITICAL|ERROR' "$work/log"; then
        exit 1
    fi
    kill "$app"
    wait "$app" 2>/dev/null || true
    app=
    echo "GTK $backend media discovery, confirmation and cancellation passed"
done
