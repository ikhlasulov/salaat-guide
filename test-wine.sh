#!/usr/bin/env bash
# Run core tests and a GUI smoke test under a locally available 32-bit Wine
# (system package or portable Wine). No container images required.
set -euo pipefail

cd "$(dirname "$0")"

command -v wine >/dev/null 2>&1 || {
    echo "wine not found in PATH (set PATH to a portable Wine build)." >&2
    exit 1
}
command -v xvfb-run >/dev/null 2>&1 || {
    echo "xvfb-run not found." >&2
    exit 1
}

make build/test_guide.exe dist/SalaatGuide.exe >/dev/null

TMPROOT="$(mktemp -d)"
trap 'rm -rf "$TMPROOT"' EXIT
export WINEPREFIX="${WINEPREFIX:-$TMPROOT/prefix}"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:-mscoree,mshtml=}"
export WINEDLLPATH="${WINEDLLPATH:-}"
if [ ! -d "$WINEPREFIX" ]; then
    xvfb-run -a wineboot --init >/dev/null 2>&1 || true
    wineserver -w || true
fi
# Desktop Integration -> No Theme: classic Win32 colours and controls instead
# of the built-in Wine Light theme (same registry changes as winecfg).
cat > "$TMPROOT/no-theme.reg" <<'REG'
Windows Registry Editor Version 5.00

[HKEY_CURRENT_USER\Control Panel\Colors]
"ActiveBorder"="212 208 200"
"ActiveTitle"="10 36 106"
"AppWorkSpace"="128 128 128"
"Background"="58 110 165"
"ButtonAlternateFace"="181 181 181"
"ButtonDkShadow"="64 64 64"
"ButtonFace"="212 208 200"
"ButtonHilight"="255 255 255"
"ButtonLight"="212 208 200"
"ButtonShadow"="128 128 128"
"ButtonText"="0 0 0"
"GradientActiveTitle"="166 202 240"
"GradientInactiveTitle"="192 192 192"
"GrayText"="128 128 128"
"Hilight"="10 36 106"
"HilightText"="255 255 255"
"HotTrackingColor"="0 0 200"
"InactiveBorder"="212 208 200"
"InactiveTitle"="128 128 128"
"InactiveTitleText"="212 208 200"
"InfoText"="0 0 0"
"InfoWindow"="255 255 225"
"Menu"="212 208 200"
"MenuBar"="212 208 200"
"MenuHilight"="10 36 106"
"MenuText"="0 0 0"
"Scrollbar"="212 208 200"
"TitleText"="255 255 255"
"Window"="255 255 255"
"WindowFrame"="0 0 0"
"WindowText"="0 0 0"

[HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\ThemeManager]
"ThemeActive"="0"
"ColorName"=-
"DllName"=-
"LoadedBefore"=-
"SizeName"=-
REG
xvfb-run -a wine reg import "$TMPROOT/no-theme.reg" >/dev/null 2>&1 || true

echo "== unit tests =="
(cd build && xvfb-run -a wine test_guide.exe)

if ! command -v xdotool >/dev/null 2>&1; then
    echo "xdotool not found; skipping GUI smoke test."
    exit 0
fi

echo "== app smoke =="
mkdir -p tests/out
DATA="$TMPROOT/data"
mkdir -p "$DATA"
export SALAAT_GUIDE_DATA_DIR="Z:$(echo "$DATA" | sed 's#/#\\\\#g')"
xvfb-run -a -s "-screen 0 1280x900x24" bash -lc '
    set -e
    shot() {
        xdotool mousemove 1250 880 2>/dev/null || true
        sleep 0.15
        if command -v import >/dev/null 2>&1; then
            import -window root "$1" 2>/dev/null || true
        elif command -v ffmpeg >/dev/null 2>&1; then
            ffmpeg -loglevel error -f x11grab -video_size 1280x900 \
                -i "$DISPLAY" -frames:v 1 -y "$1" 2>/dev/null || true
        fi
    }
    wine dist/SalaatGuide.exe &
    APP_PID=$!
    for i in $(seq 1 40); do
        sleep 0.5
        if xdotool search --name "Salaat Guide" >/dev/null 2>&1; then break; fi
    done
    sleep 2
    WID=$(xdotool search --name "Salaat Guide" | head -n 1 || true)
    shot tests/out/app.png
    if [ -n "$WID" ]; then
        xdotool windowactivate --sync "$WID" 2>/dev/null || true
        # The prayer list has focus: Enter opens the selected (Fajr) lesson.
        xdotool key --window "$WID" Return 2>/dev/null || true
        sleep 1.2
        shot tests/out/step.png
        # Step 2: Takbir (two images side by side).
        xdotool key --window "$WID" Right 2>/dev/null || true
        sleep 0.8
        shot tests/out/step2.png
        # Step 3: Qiyam.
        xdotool key --window "$WID" Right 2>/dev/null || true
        sleep 0.8
        shot tests/out/step3.png
        # Step 7: Jalsa (two images stacked vertically).
        for i in 1 2 3 4; do
            xdotool key --window "$WID" Right 2>/dev/null || true
            sleep 0.25
        done
        sleep 0.6
        shot tests/out/jalsa.png
        # Step 16: Salam (right and left turns).
        for i in 1 2 3 4 5 6 7 8 9; do
            xdotool key --window "$WID" Right 2>/dev/null || true
            sleep 0.2
        done
        sleep 0.6
        shot tests/out/salam.png
        # Last step and the finish page, then Enter returns to the overview.
        xdotool key --window "$WID" Right 2>/dev/null || true
        sleep 0.4
        xdotool key --window "$WID" Right 2>/dev/null || true
        sleep 0.8
        shot tests/out/finish.png
        xdotool key --window "$WID" Return 2>/dev/null || true
        sleep 0.8
        # Wudu (Ctrl+2), next step.
        xdotool key --window "$WID" ctrl+2 2>/dev/null || true
        sleep 1.0
        shot tests/out/wudu.png
        xdotool key --window "$WID" Right 2>/dev/null || true
        sleep 0.7
        shot tests/out/wudu2.png
        # Positions (Ctrl+3).
        xdotool key --window "$WID" ctrl+3 2>/dev/null || true
        sleep 1.0
        shot tests/out/positions.png
        # About index (Ctrl+4), open the selected article with Enter.
        xdotool key --window "$WID" ctrl+4 2>/dev/null || true
        sleep 1.0
        shot tests/out/about.png
        xdotool key --window "$WID" Return 2>/dev/null || true
        sleep 0.9
        shot tests/out/article.png
        xdotool key --window "$WID" Escape 2>/dev/null || true
        sleep 0.6
        # Formulas (Ctrl+5) and short surahs (Ctrl+6).
        xdotool key --window "$WID" ctrl+5 2>/dev/null || true
        sleep 1.0
        shot tests/out/formulas.png
        xdotool key --window "$WID" ctrl+6 2>/dev/null || true
        sleep 1.0
        shot tests/out/surahs.png
        # About dialog (F1), then close it with Enter.
        xdotool key --window "$WID" F1 2>/dev/null || true
        sleep 1.0
        shot tests/out/about_dialog.png
        xdotool key --window "$WID" Return 2>/dev/null || true
        sleep 0.5
    fi
    kill $APP_PID 2>/dev/null || true
    sleep 1
'
wineserver -k 2>/dev/null || true
echo "Screenshots: tests/out/*.png"
