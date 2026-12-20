#!/bin/sh
# Run with xvfb-run -a ./tests/compass-display.sh.
set -eu
build=${1:-.build/executive}
screens=${2:-.build/compass-display}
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
export GTK_A11Y=none NO_AT_BRIDGE=1 GDK_BACKEND=x11 GDK_SCALE=1 GTK_THEME=Adwaita
mkdir -p "$XDG_DATA_HOME" "$XDG_DATA_DIRS"
ln -s /usr/share/mime "$XDG_DATA_DIRS/mime"

shot() {
    sleep .25
    image="$screens/$1-${scale}x-gtk$backend.png"
    magick import -window "$window" "$image"
    actual=$(magick identify -format '%wx%h' "$image")
    test "$actual" = "$((320 * scale))x$((240 * scale))" || {
        echo "$image has unexpected size $actual" >&2
        exit 1
    }
    # Amber and black both have zero blue, including antialiased text.
    test "$(magick "$image" -channel B -separate +channel -format '%[fx:maxima]' info:)" = 0 || {
        echo "$image contains colors outside the amber palette" >&2
        exit 1
    }
}

pixel() {
    magick "$image" -format "%[hex:p{$1,$2}]" info: | cut -c1-6
}

for backend in 3 4; do
    for scale in 1 2; do
        "$build/grid-compass-gtk$backend" --scale "$scale" --amber >"$work/log" 2>&1 &
        pid=$!
        window=$(timeout 10 xdotool search --sync --onlyvisible --name "^GRiD Compass .* GTK $backend$" | head -n1)
        test -n "$window" || { cat "$work/log" >&2; exit 1; }
        xdotool windowfocus --sync "$window"
        shot splash
        xdotool key Escape Down Return Down
        shot catalog
        test "$(pixel "$((12 * scale))" "$((45 * scale))")" = F6A900
        test "$(pixel "$((12 * scale))" "$((46 * scale))")" = 000000
        xdotool key ctrl+a
        shot text-selection
        xdotool key F1
        shot help
        xdotool key Escape ctrl+a
        xdotool type gridm
        xdotool key Return Return
        shot commands
        xdotool key ctrl+u
        shot usage
        test "$(pixel "$((2 * scale))" "$((225 * scale))")" = F6A900
        test "$(pixel "$((2 * scale))" "$((215 * scale))")" = 000000
        if grep -Ei 'CRITICAL|ERROR|theme parsing' "$work/log"; then
            exit 1
        fi
        kill "$pid"
        wait "$pid" 2>/dev/null || true
        pid=
        echo "GTK $backend: ${scale}× geometry and amber-only splash, catalog, Help, Commands and Usage passed"
    done
done
