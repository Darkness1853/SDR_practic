#!/bin/bash
set -e

PROJECT_ROOT=$(cd "$(dirname "$0")" && pwd)
export CMAKE_POLICY_VERSION_MINIMUM=3.5

if [ ! -f "$PROJECT_ROOT/lib/libiio/CMakeLists.txt" ] || [ ! -f "$PROJECT_ROOT/lib/SoapySDR/CMakeLists.txt" ]; then
    echo ">>> Инициализация сабмодулей (lib/)..."
    git -C "$PROJECT_ROOT" submodule update --init --recursive
fi

echo "=========================================="
echo "    Сборка зависимостей SDR (lib/)       "
echo "=========================================="

echo ">>> [1/4] Сборка libiio..."
cd "$PROJECT_ROOT/lib/libiio"
cmake -B build -DCMAKE_INSTALL_PREFIX=install -DENABLE_IPV6=OFF -DINSTALL_UDEV_RULE=OFF
cmake --build build -j$(nproc)
cmake --install build

echo ">>> [2/4] Сборка libad9361-iio..."
cd "$PROJECT_ROOT/lib/libad9361-iio"
cmake -B build -DCMAKE_INSTALL_PREFIX=install -DCMAKE_PREFIX_PATH="$PROJECT_ROOT/lib/libiio/install"
cmake --build build -j$(nproc)
cmake --install build

echo ">>> [3/4] Сборка SoapySDR..."
cd "$PROJECT_ROOT/lib/SoapySDR"
cmake -B build -DCMAKE_INSTALL_PREFIX=install
cmake --build build -j$(nproc)
cmake --install build

echo ">>> [4/4] Сборка SoapyPlutoSDR..."
cd "$PROJECT_ROOT/lib/SoapyPlutoSDR"
cmake -B build -DCMAKE_INSTALL_PREFIX=install \
    -DCMAKE_PREFIX_PATH="$PROJECT_ROOT/lib/libiio/install;$PROJECT_ROOT/lib/libad9361-iio/install" \
    -DSoapySDR_DIR="$PROJECT_ROOT/lib/SoapySDR/install/share/cmake/SoapySDR"
cmake --build build -j$(nproc)
cmake --install build

echo "=========================================="
echo " [OK] Все библиотеки успешно собраны!      "
echo "=========================================="
