#!/bin/sh
# Run with xvfb-run -a ./tests/compass-catalog.sh.
set -eu
build=${1:-.build/executive}
screens=${2:-.build/compass-catalog}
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
export GTK_A11Y=none NO_AT_BRIDGE=1 GDK_BACKEND=x11 GDK_SCALE=1
mkdir -p "$XDG_DATA_HOME/applications" "$XDG_DATA_DIRS"
ln -s /usr/share/mime "$XDG_DATA_DIRS/mime"
cat > "$XDG_DATA_HOME/applications/grid-system-errors.desktop" <<ENTRY
[Desktop Entry]
Type=Application
Name=System Errors
Exec=/usr/bin/touch $work/launched
ENTRY

shot() {
    sleep .2
    magick import -window "$window" "$screens/$1-gtk$backend.png"
}

pixel() {
    magick "$screens/$1-gtk$backend.png" -format "%[hex:p{24,$2}]" info: | cut -c1-6
}

crop() {
    magick "$screens/$1-gtk$backend.png" -crop "$2" +repage -format '%#' info:
}

verify_first_row() {
    test "$(pixel "$1" 72)" = F6A900
    test "$(pixel "$1" 91)" = F6A900
    test "$(pixel "$1" 92)" = 000000
}

select_font() {
    xdotool key ctrl+a
    xdotool type "GRiD $1"
    xdotool key Return Return ctrl+a
    xdotool type '@sys'
}

for backend in 3 4; do
    "$build/grid-compass-gtk$backend" --menu >"$work/log" 2>&1 &
    pid=$!
    window=$(timeout 10 xdotool search --sync --onlyvisible --name "^GRiD Compass .* GTK $backend$" | head -n1)
    test -n "$window" || { cat "$work/log" >&2; exit 1; }
    xdotool windowfocus --sync "$window"
    xdotool key Down Return Down
    shot modern
    verify_first_row modern
    xdotool key F9
    shot historical
    verify_first_row historical
    # The historical name and Kind stay in place. Only the description area changes.
    test "$(crop modern 120x16+30+74)" = "$(crop historical 120x16+30+74)"
    test "$(crop modern 290x16+160+74)" != "$(crop historical 290x16+160+74)"
    test "$(crop modern 120x16+480+74)" = "$(crop historical 120x16+480+74)"
    xdotool key F9
    shot modern-again
    test "$(crop modern 590x20+22+72)" = "$(crop modern-again 590x20+22+72)"

    for font in 53 80 64; do
        select_font "$font"
        shot "font-$font"
        verify_first_row "font-$font"
    done
    test "$(crop font-53 120x16+30+74)" != "$(crop font-80 120x16+30+74)"
    test "$(crop font-53 120x16+30+74)" != "$(crop font-64 120x16+30+74)"
    test "$(crop font-64 120x16+30+74)" = "$(crop modern 120x16+30+74)"
    xdotool key F9 Return Return
    for attempt in 1 2 3 4 5 6 7 8 9 10; do
        [ ! -f "$work/launched" ] || break
        sleep .2
    done
    test -f "$work/launched" || { cat "$work/log" >&2; exit 1; }
    rm "$work/launched"
    if grep -E 'CRITICAL|ERROR' "$work/log"; then
        exit 1
    fi
    kill "$pid"
    wait "$pid" 2>/dev/null || true
    pid=
    echo "GTK $backend row bounds, Historical Mode, font switching and diagnostics launch passed"
done
