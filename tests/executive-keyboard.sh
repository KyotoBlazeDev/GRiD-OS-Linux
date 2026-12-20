#!/bin/sh
# Run in an isolated X11 session with xvfb-run -a.
set -eu
build_dir=${1:-.build/executive}
edition=${2:-c}
case "$edition" in
    c) backends='3 4' ;;
    python) backends=3 ;;
    *) exit 2 ;;
esac
work=$(mktemp -d)
app_pid=
cleanup() {
    if [ -n "$app_pid" ]; then
        kill "$app_pid" 2>/dev/null || true
        wait "$app_pid" 2>/dev/null || true
    fi
    rm -rf "$work"
}
trap cleanup EXIT
export XDG_DATA_HOME="$work/data" XDG_DATA_DIRS="$work/system"
export GTK_A11Y=none NO_AT_BRIDGE=1 GDK_BACKEND=x11
mkdir -p "$XDG_DATA_HOME/applications" "$XDG_DATA_DIRS"
ln -s /usr/share/mime "$XDG_DATA_DIRS/mime"
for name in Editor 'Editor Extra' Other; do
    marker=$(printf '%s' "$name" | tr ' ' '-')
    cat > "$XDG_DATA_HOME/applications/$marker.desktop" <<ENTRY
[Desktop Entry]
Type=Application
Name=$name
Comment=Test application
Exec=/usr/bin/touch $work/$marker
ENTRY
done

wait_for_marker() {
    for attempt in 1 2 3 4 5 6 7 8 9 10; do
        [ ! -f "$work/$1" ] || return 0
        sleep 0.2
    done
    echo "GTK $backend did not launch $1" >&2
    cat "$work/log" >&2
    return 1
}

for backend in $backends; do
    if [ "$edition" = python ]; then
        ./overlay/usr/local/bin/grid-executive-python >"$work/log" 2>&1 &
    else
        "$build_dir/grid-executive-gtk$backend" >"$work/log" 2>&1 &
    fi
    app_pid=$!
    window=$(timeout 10 xdotool search --sync --onlyvisible --name '^GRiD Executive$' | head -n1)
    test -n "$window" || { cat "$work/log" >&2; exit 1; }
    xdotool windowfocus --sync "$window"
    xdotool type Editor
    xdotool key Return
    wait_for_marker Editor
    test ! -e "$work/Editor-Extra"
    xdotool key Down Return
    wait_for_marker Editor-Extra
    xdotool key Escape ctrl+a
    xdotool type Other
    xdotool key ctrl+Return
    wait_for_marker Other
    xdotool key ctrl+Escape
    xdotool type Editor
    rm "$work/Editor-Extra"
    xdotool key Page_Down Return
    wait_for_marker Editor-Extra
    kill "$app_pid"
    wait "$app_pid" 2>/dev/null || true
    app_pid=
    if grep -E 'CRITICAL|ERROR' "$work/log"; then
        exit 1
    fi
    rm "$work/Editor" "$work/Editor-Extra" "$work/Other"
    echo "$edition GTK $backend Executive keyboard smoke passed"
done
