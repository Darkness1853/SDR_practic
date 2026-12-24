#!/bin/bash
set -e

PROJECT_ROOT=$(cd "$(dirname "$0")" && pwd)

export LD_LIBRARY_PATH=\
$PROJECT_ROOT/lib/SoapySDR/install/lib:\
$PROJECT_ROOT/lib/libiio/install/lib:\
$PROJECT_ROOT/lib/libad9361-iio/install/lib:\
$LD_LIBRARY_PATH

export SOAPY_SDR_PLUGIN_PATH=\
$PROJECT_ROOT/lib/SoapyPlutoSDR/install/lib/SoapySDR/modules0.8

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
    local soapy_bin="$PROJECT_ROOT/lib/SoapySDR/install/bin/SoapySDRUtil"
    if [ ! -x "$soapy_bin" ]; then
        soapy_bin="SoapySDRUtil"
    fi
    "$soapy_bin" --find="driver=plutosdr" 2>/dev/null | python3 -c '
import sys, re
uris = []
for line in sys.stdin:
    m = re.search(r"^\s*uri\s*=\s*(\S+)", line)
    if m:
        u = m.group(1)
        if u not in uris:
            uris.append(u)
usb = [u for u in uris if u.startswith("usb:")]
other = [u for u in uris if not u.startswith("usb:")]
ordered = usb + other
for u in ordered:
    print(u)
'
}

if [ "$#" -eq 0 ]; then
    mapfile -t FOUND_URIS < <(detect_pluto_uris)
    if [ "${#FOUND_URIS[@]}" -lt 2 ]; then
        echo "Не найдено 2 устройства PlutoSDR (найдено: ${#FOUND_URIS[@]})."
        echo "Использование: $0 [<адрес_TX> <адрес_RX>]"
        echo "Пример: $0 192.168.2.1 192.168.3.1 или $0 6.2.5 3.2.5"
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
    echo "Без аргументов: автопоиск 2 подключенных PlutoSDR."
    echo "Пример: $0 192.168.2.1 192.168.3.1"
    echo "Пример: $0 6.2.5 3.2.5"
    exit 1
fi

GUI_PID=""
TX_PID=""

cleanup() {
    if [ -n "$TX_PID" ]; then
        sudo kill -TERM "$TX_PID" 2>/dev/null || true
        wait "$TX_PID" 2>/dev/null || true
        TX_PID=""
    fi
    if [ -n "$GUI_PID" ]; then
        sudo kill -TERM "$GUI_PID" 2>/dev/null || true
        wait "$GUI_PID" 2>/dev/null || true
        GUI_PID=""
    fi
    stty onlcr 2>/dev/null || true
}

trap 'cleanup; exit 130' INT TERM

sudo -v

sudo env \
    LD_LIBRARY_PATH="$LD_LIBRARY_PATH" \
    SOAPY_SDR_PLUGIN_PATH="$SOAPY_SDR_PLUGIN_PATH" \
    DISPLAY="$DISPLAY" \
    XAUTHORITY="$XAUTHORITY" \
    WAYLAND_DISPLAY="$WAYLAND_DISPLAY" \
    XDG_RUNTIME_DIR="$XDG_RUNTIME_DIR" \
    "$PROJECT_ROOT/build/sdr_gui" "$URI_RX" < /dev/null &
GUI_PID=$!

sleep 1.5

sudo env \
    LD_LIBRARY_PATH="$LD_LIBRARY_PATH" \
    SOAPY_SDR_PLUGIN_PATH="$SOAPY_SDR_PLUGIN_PATH" \
    "$PROJECT_ROOT/build/main_tx" "$URI_TX" < /dev/null &
TX_PID=$!

RX_RC=0
wait "$GUI_PID" || RX_RC=$?
GUI_PID=""

cleanup
TX_RC=0

[ "$TX_RC" -eq 0 ] && [ "$RX_RC" -eq 0 ]
