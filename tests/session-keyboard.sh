#!/bin/sh
# Run with xvfb-run -a dbus-run-session -- ./tests/session-keyboard.sh.
set -eu
build=${1:-.build/executive}
work=$(mktemp -d)
app=
wm=
cleanup() {
    for pid in "$app" "$wm"; do
        if [ -n "$pid" ]; then
            kill "$pid" 2>/dev/null || true
            wait "$pid" 2>/dev/null || true
        fi
    done
    rm -rf "$work"
}
trap cleanup EXIT
export GRID_COMPASS_ASSETS="$PWD/overlay/usr/share/gridos/compass-gtk"
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" XDG_DATA_DIRS="$work/system"
export GTK_A11Y=none NO_AT_BRIDGE=1 GDK_BACKEND=x11
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME/applications" "$XDG_DATA_DIRS"
ln -s /usr/share/mime "$XDG_DATA_DIRS/mime"
cat > "$XDG_DATA_HOME/applications/gridos-session-test.desktop" <<'ENTRY'
[Desktop Entry]
Type=Application
Name=Session test client
Exec=/usr/bin/xmessage -title "Executive test client" -default okay Close
ENTRY

wait_for() {
    for attempt in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
        if "$@"; then return 0; fi
        sleep .15
    done
    echo "Timed out: $*" >&2
    return 1
}

has_wm() { xprop -root _NET_SUPPORTING_WM_CHECK | grep -q 'window id'; }
fullscreen() { xprop -id "$1" _NET_WM_STATE | grep -q '_NET_WM_STATE_FULLSCREEN'; }
windowed() { ! fullscreen "$1"; }
focused() { [ "$(xdotool getactivewindow 2>/dev/null)" = "$1" ]; }
window_named() { timeout 8 xdotool search --sync --onlyvisible --name "$1" | head -n 1; }
stop_app() {
    kill "$app"
    wait "$app" 2>/dev/null || true
    app=
}

xfwm4 --compositor=off >"$work/wm.log" 2>&1 &
wm=$!
wait_for has_wm

for backend in 3 4; do
    "$build/grid-executive-gtk$backend" >"$work/executive.log" 2>&1 &
    app=$!
    executive=$(window_named '^GRiD Executive$')
    test -n "$executive"
    wait_for fullscreen "$executive"
    xdotool windowactivate --sync "$executive"
    xdotool key F11
    wait_for windowed "$executive"
    xdotool key F11
    wait_for fullscreen "$executive"
    xdotool key F5 F6 F7 F8
    xdotool type 'Session test'
    xdotool key Return
    client=$(window_named '^Executive test client$')
    test -n "$client"
    wait_for focused "$client"
    xdotool key Return
    wait_for focused "$executive"
    wait_for fullscreen "$executive"
    stop_app

    "$build/grid-compass-gtk$backend" --menu >"$work/compass.log" 2>&1 &
    app=$!
    compass=$(window_named "^GRiD Compass .* GTK $backend$")
    test -n "$compass"
    wait_for fullscreen "$compass"
    xdotool windowactivate --sync "$compass"
    xdotool key F11
    wait_for windowed "$compass"
    xdotool key F11
    wait_for fullscreen "$compass"
    xdotool key F11
    wait_for windowed "$compass"
    xdotool key Down Return F5 F6 F7 F8 ctrl+a
    xdotool type gridm
    xdotool key Return Return ctrl+u Escape
    if grep -E 'CRITICAL|ERROR' "$work/executive.log" "$work/compass.log"; then
        exit 1
    fi
    stop_app
    echo "GTK $backend fullscreen, sorting keys and Executive focus return passed"
done


/usr/bin/python3 "$GRID_COMPASS_ASSETS/compass-python.py" --menu >"$work/compass-python.log" 2>&1 &
app=$!
compass=$(window_named '^GRiD Compass .* GTK 3$')
test -n "$compass"
wait_for fullscreen "$compass"
xdotool windowactivate --sync "$compass"
xdotool key F11
wait_for windowed "$compass"
stop_app
echo "Python GTK 3 Compass starts fullscreen and exits fullscreen with F11"
