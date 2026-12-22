cmake_minimum_required(VERSION 3.16)
project(PlutoSDR CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Debug)

set(LIB_ROOT        ${CMAKE_SOURCE_DIR}/lib)
set(SOAPY_SDR_ROOT  ${LIB_ROOT}/SoapySDR/install)
set(LIBIIO_ROOT     ${LIB_ROOT}/libiio/install)
set(LIBAD9361_ROOT  ${LIB_ROOT}/libad9361-iio/install)

if(NOT EXISTS "${SOAPY_SDR_ROOT}")
    message(FATAL_ERROR "Не найдена установленная библиотека SoapySDR (${SOAPY_SDR_ROOT}). Сначала выполните: ./build_libs.sh")
endif()

list(APPEND CMAKE_PREFIX_PATH ${SOAPY_SDR_ROOT})
list(APPEND CMAKE_PREFIX_PATH ${LIBIIO_ROOT})
list(APPEND CMAKE_PREFIX_PATH ${LIBAD9361_ROOT})

find_package(SoapySDR REQUIRED)

add_executable(main_tx
    src/tx_main.cpp
    src/sdr_device.cpp
    src/tx_signal.cpp
)
target_include_directories(main_tx PRIVATE include ${SOAPY_SDR_ROOT}/include)
target_link_directories(main_tx PRIVATE
    ${SOAPY_SDR_ROOT}/lib
    ${LIBIIO_ROOT}/lib
    ${LIBAD9361_ROOT}/lib
)
target_link_libraries(main_tx PRIVATE ${SoapySDR_LIBRARIES} m)

add_executable(main_rx
    src/rx_main.cpp
    src/sdr_device.cpp
)
target_include_directories(main_rx PRIVATE include ${SOAPY_SDR_ROOT}/include)
target_link_directories(main_rx PRIVATE
    ${SOAPY_SDR_ROOT}/lib
    ${LIBIIO_ROOT}/lib
    ${LIBAD9361_ROOT}/lib
)
target_link_libraries(main_rx PRIVATE ${SoapySDR_LIBRARIES} m)

find_package(SDL2 QUIET)
find_package(OpenGL QUIET)

if(SDL2_FOUND AND OpenGL_FOUND)
    set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/gui/third_party/imgui)
    set(IMPLOT_DIR ${CMAKE_SOURCE_DIR}/gui/third_party/implot)

    add_library(imgui STATIC
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp
        ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
        ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends ${SDL2_INCLUDE_DIRS})

    add_library(implot STATIC
        ${IMPLOT_DIR}/implot.cpp
        ${IMPLOT_DIR}/implot_items.cpp
    )
    target_include_directories(implot PUBLIC ${IMPLOT_DIR})
    target_link_libraries(implot PUBLIC imgui)

    add_executable(sdr_gui
        gui/main_gui.cpp
        gui/sdr_gui.cpp
        src/sdr_device.cpp
        src/rx_dsp.cpp
    )
    target_include_directories(sdr_gui PRIVATE gui include ${SOAPY_SDR_ROOT}/include ${SDL2_INCLUDE_DIRS})
    target_link_directories(sdr_gui PRIVATE
        ${SOAPY_SDR_ROOT}/lib
        ${LIBIIO_ROOT}/lib
        ${LIBAD9361_ROOT}/lib
    )
    target_link_libraries(sdr_gui PRIVATE imgui implot ${SDL2_LIBRARIES} OpenGL::GL ${SoapySDR_LIBRARIES} dl)
else()
    message(STATUS "SDL2 or OpenGL dev packages not found; skipping sdr_gui. Install: sudo apt install -y libsdl2-dev libgl-dev")
endif()
