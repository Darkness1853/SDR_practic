#!/bin/bash
set -e

if [ -z "$1" ] || [ -z "$2" ]; then
    echo "Использование: $0 <адрес_TX> <адрес_RX>"
    echo "Пример: $0 192.168.2.1 192.168.3.1"
    echo "Пример: $0 usb:3.5.5 usb:6.5.5"
    echo "Команда для просмотра SDR: SoapySDRUtil --find="driver=plutosdr""
    exit 1
fi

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

URI_TX=$(normalize_uri "$1")
URI_RX=$(normalize_uri "$2")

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
