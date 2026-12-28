#!/bin/bash
set -e

PROJECT_ROOT=$(cd "$(dirname "$0")" && pwd)
BUILD_DIR="${1:-$PROJECT_ROOT/build}"
DIST_NAME="plutosdr-linux-x86_64"
STAGE_DIR="$PROJECT_ROOT/dist/$DIST_NAME"
ARCHIVE_PATH="$PROJECT_ROOT/dist/$DIST_NAME.tar.gz"

if [ ! -x "$BUILD_DIR/sdr_gui" ] || [ ! -x "$BUILD_DIR/main_tx" ] || [ ! -x "$BUILD_DIR/main_rx" ]; then
    echo "Не найдены собранные бинарники в $BUILD_DIR. Сначала соберите проект (cmake --build build)."
    exit 1
fi

rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR/bin" "$STAGE_DIR/lib/SoapySDR/modules0.8" "$STAGE_DIR/samples"

cp "$BUILD_DIR/sdr_gui" "$BUILD_DIR/main_tx" "$BUILD_DIR/main_rx" "$STAGE_DIR/bin/"
if [ -x "$PROJECT_ROOT/lib/SoapySDR/install/bin/SoapySDRUtil" ]; then
    cp "$PROJECT_ROOT/lib/SoapySDR/install/bin/SoapySDRUtil" "$STAGE_DIR/bin/"
fi

cp -a "$PROJECT_ROOT/lib/SoapySDR/install/lib/libSoapySDR.so"* "$STAGE_DIR/lib/"
cp -a "$PROJECT_ROOT/lib/libiio/install/lib/libiio.so"* "$STAGE_DIR/lib/"
cp -a "$PROJECT_ROOT/lib/libad9361-iio/install/lib/libad9361.so"* "$STAGE_DIR/lib/"
cp -a "$PROJECT_ROOT/lib/SoapyPlutoSDR/install/lib/SoapySDR/modules0.8/"*.so "$STAGE_DIR/lib/SoapySDR/modules0.8/"

if [ -f "$PROJECT_ROOT/test/sample_qpsk.pcm" ]; then
    cp "$PROJECT_ROOT/test/sample_qpsk.pcm" "$STAGE_DIR/samples/"
fi
if [ -f "$PROJECT_ROOT/test/sample_bpsk.pcm" ]; then
    cp "$PROJECT_ROOT/test/sample_bpsk.pcm" "$STAGE_DIR/samples/"
fi

cat > "$STAGE_DIR/sdr_gui" <<'EOF'
#!/bin/bash
DIR=$(cd "$(dirname "$0")" && pwd)
export LD_LIBRARY_PATH="$DIR/lib:$LD_LIBRARY_PATH"
export SOAPY_SDR_PLUGIN_PATH="$DIR/lib/SoapySDR/modules0.8"
if [ "$#" -eq 0 ] && [ -f "$DIR/samples/sample_qpsk.pcm" ]; then
    exec "$DIR/bin/sdr_gui" "$DIR/samples/sample_qpsk.pcm" --week 15 --offset 3466 --length 4390
fi
exec "$DIR/bin/sdr_gui" "$@"
EOF

cat > "$STAGE_DIR/main_tx" <<'EOF'
#!/bin/bash
DIR=$(cd "$(dirname "$0")" && pwd)
export LD_LIBRARY_PATH="$DIR/lib:$LD_LIBRARY_PATH"
export SOAPY_SDR_PLUGIN_PATH="$DIR/lib/SoapySDR/modules0.8"
exec "$DIR/bin/main_tx" "$@"
EOF

cat > "$STAGE_DIR/main_rx" <<'EOF'
#!/bin/bash
DIR=$(cd "$(dirname "$0")" && pwd)
export LD_LIBRARY_PATH="$DIR/lib:$LD_LIBRARY_PATH"
export SOAPY_SDR_PLUGIN_PATH="$DIR/lib/SoapySDR/modules0.8"
exec "$DIR/bin/main_rx" "$@"
EOF

cat > "$STAGE_DIR/run.sh" <<'EOF'
#!/bin/bash
set -e

DIR=$(cd "$(dirname "$0")" && pwd)
export LD_LIBRARY_PATH="$DIR/lib:$LD_LIBRARY_PATH"
export SOAPY_SDR_PLUGIN_PATH="$DIR/lib/SoapySDR/modules0.8"

normalize_uri() {
    if [[ "$1" == *:* ]]; then
        echo "$1"
    elif [[ "$1" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
        echo "usb:$1"
    else
        echo "ip:$1"
    fi
}

detect_pluto_uris() {
    "$DIR/bin/SoapySDRUtil" --find="driver=plutosdr" 2>/dev/null | python3 -c '
import sys, re
uris = []
for line in sys.stdin:
    m = re.search(r"^\s*uri\s*=\s*(\S+)", line)
    if m and m.group(1) not in uris:
        uris.append(m.group(1))
usb = [u for u in uris if u.startswith("usb:")]
other = [u for u in uris if not u.startswith("usb:")]
for u in usb + other:
    print(u)
'
}

if [ "$#" -eq 0 ]; then
    mapfile -t FOUND_URIS < <(detect_pluto_uris)
    if [ "${#FOUND_URIS[@]}" -lt 2 ]; then
        echo "Не найдено 2 устройства PlutoSDR (найдено: ${#FOUND_URIS[@]})."
        echo "Использование: $0 [<адрес_TX> <адрес_RX>]"
        echo "Для теста без плат: ./sdr_gui"
        exit 1
    fi
    URI_TX="${FOUND_URIS[0]}"
    URI_RX="${FOUND_URIS[1]}"
    echo "[run.sh] Автопоиск PlutoSDR: TX=$URI_TX | RX=$URI_RX"
elif [ "$#" -ge 2 ]; then
    URI_TX=$(normalize_uri "$1")
    URI_RX=$(normalize_uri "$2")
else
    echo "Использование: $0 [<адрес_TX> <адрес_RX>]"
    exit 1
fi

GUI_PID=""
TX_PID=""

cleanup() {
    if [ -n "$TX_PID" ]; then
        kill -TERM "$TX_PID" 2>/dev/null || true
        wait "$TX_PID" 2>/dev/null || true
        TX_PID=""
    fi
    if [ -n "$GUI_PID" ]; then
        kill -TERM "$GUI_PID" 2>/dev/null || true
        wait "$GUI_PID" 2>/dev/null || true
        GUI_PID=""
    fi
}

trap 'cleanup; exit 130' INT TERM

"$DIR/bin/sdr_gui" "$URI_RX" < /dev/null &
GUI_PID=$!
sleep 2.0
"$DIR/bin/main_tx" "$URI_TX" < /dev/null &
TX_PID=$!

wait "$GUI_PID" || true
GUI_PID=""
cleanup
EOF

cat > "$STAGE_DIR/README.txt" <<'EOF'
PlutoSDR Signal Analyzer (Portable Linux x86_64)

1. Тест без плат ADALM-Pluto (на готовых реальных записях):
   ./sdr_gui
   (откроет QPSK-запись samples/sample_qpsk.pcm с декодированием "SDR_Hello")

   Для BPSK-записи:
   ./sdr_gui samples/sample_bpsk.pcm --week 15 --bpsk --offset 2808 --length 4390

2. Запуск с двумя платами ADALM-Pluto:
   ./run.sh
   (или вручную: ./run.sh 3.2.5 6.2.5)

3. Если в системе не хватает SDL2/USB runtime-библиотек (обычно уже есть):
   sudo apt install -y libsdl2-2.0-0 libusb-1.0-0 libgl1
EOF

chmod +x "$STAGE_DIR/sdr_gui" "$STAGE_DIR/main_tx" "$STAGE_DIR/main_rx" "$STAGE_DIR/run.sh"

tar -C "$PROJECT_ROOT/dist" -czf "$ARCHIVE_PATH" "$DIST_NAME"
ls -lh "$ARCHIVE_PATH"
