#!/bin/sh
# Run in an isolated X11 session with xvfb-run -a.
set -eu
build=${1:-.build/executive}
screens=${2:-.build/compass-keyboard}
edition=${3:-c}
case "$edition" in
    c) backends='3 4'; desktop_id=grid-executive ;;
    python) backends=3; desktop_id=grid-executive-python ;;
    *) exit 2 ;;
esac
mkdir -p "$screens"
work=$(mktemp -d)
pid=
cleanup() {
    if [ -n "$pid" ]; then
        kill "$pid" 2>/dev/null || true
        wait "$pid" 2>/dev/null || true
    fi
    rm -rf "$work"
}
trap cleanup EXIT
export GRID_COMPASS_ASSETS="$PWD/overlay/usr/share/gridos/compass-gtk"
export XDG_DATA_HOME="$work/data" XDG_DATA_DIRS="$work/system"
export GTK_A11Y=none NO_AT_BRIDGE=1 GDK_BACKEND=x11
mkdir -p "$XDG_DATA_HOME/applications" "$XDG_DATA_DIRS"
ln -s /usr/share/mime "$XDG_DATA_DIRS/mime"
cat > "$XDG_DATA_HOME/applications/$desktop_id.desktop" <<ENTRY
[Desktop Entry]
Type=Application
Name=GRiD Executive
Exec=/usr/bin/touch $work/launched
ENTRY
cat > "$XDG_DATA_HOME/applications/grid-system-errors.desktop" <<ENTRY
[Desktop Entry]
Type=Application
Name=System Errors
Exec=/usr/bin/touch $work/diagnostics
ENTRY

shot() {
    sleep 0.25
    magick import -window "$window" "$screens/$1-gtk$backend.png"
}

pixel() {
    magick "$screens/$1-gtk$backend.png" -format "%[hex:p{4,$2}]" info: | cut -c1-6
}

for backend in $backends; do
    if [ "$edition" = python ]; then
        /usr/bin/python3 "$GRID_COMPASS_ASSETS/compass-python.py" --menu >"$work/log" 2>&1 &
    else
        "$build/grid-compass-gtk$backend" --menu >"$work/log" 2>&1 &
    fi
    pid=$!
    window=$(timeout 10 xdotool search --sync --onlyvisible --name "^GRiD Compass .* GTK $backend$" | head -n1)
    test -n "$window" || { cat "$work/log" >&2; exit 1; }
    xdotool windowfocus --sync "$window"
    xdotool key Down Return Page_Down ctrl+a
    xdotool type gridm
    xdotool key Return Return ctrl+u
    shot usage
    test "$(pixel usage 450)" = F6A900
    test "$(pixel usage 430)" = 000000
    xdotool key Escape
    shot commands
    test "$(pixel commands 430)" = F6A900
    xdotool key Return
    shot usage-enter
    test "$(pixel usage-enter 430)" = 000000
    xdotool key Escape Escape ctrl+a
    xdotool type exec
    xdotool key Return Return
    for attempt in 1 2 3 4 5 6 7 8 9 10; do
        [ ! -f "$work/launched" ] || break
        sleep .2
    done
    test -f "$work/launched" || { cat "$work/log" >&2; exit 1; }
    rm "$work/launched"
    xdotool key Down Return
    xdotool type '@sys'
    xdotool key Return Return
    for attempt in 1 2 3 4 5 6 7 8 9 10; do
        [ ! -f "$work/diagnostics" ] || break
        sleep .2
    done
    test -f "$work/diagnostics"
    rm "$work/diagnostics"
    if grep -E 'CRITICAL|ERROR' "$work/log"; then
        exit 1
    fi
    kill "$pid"
    wait "$pid" 2>/dev/null || true
    pid=
    echo "$edition GTK $backend Compass keyboard smoke passed"
done
