<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

<h1 align="center">𝐻𝒾 𝓉𝒽𝑒𝓇𝑒, 𝐼'𝓂 <a href="https://t.me/Cocosik1558" target="_blank">𝒫𝑒𝓉𝑒𝓇 𝒩𝑔𝓊𝑒𝓃</a> 
<img src="https://github.com/blackcater/blackcater/raw/main/images/Hi.gif" height="32"/></h1>
<h3 align="center">3rd Year Student at SibSUTIS | Faculty of Computer Science | Group IKS-433</h3>
<p align="center">
  <img src="https://readme-typing-svg.demolab.com?font=Fira+Code&pause=1000&width=435&center=true&lines=Software+Defined+Radio+(SDR);Adalm-Pluto+SDR+%26+GNU+Radio;We+are+making+the+future+better." alt="Typing SVG" />
</p>

<p align="center">
  <img src="docs/images/practice.png" alt="SDR Practice" width="600">
</p>

# Educational / Industrial Practice - SDR (2026-2027)

**Student:** Nguyen D. K. 
**Group:** IKS-433  
**University:** SibSUTIS (Siberian State University of Telecommunications and Information Sciences)  
**Instructors:** Akhpashev R.V., Kalachikov A.A., Popovich I.A.  
**Course Materials:** [Yonote Platform](https://sibsutis-rush.yonote.ru/share/bc7d3333-c679-4bb7-881a-9664c2e19313)

---

## Table of Contents

- [Educational / Industrial Practice - SDR (2026-2027)](#educational--industrial-practice---sdr-2026-2027)
  - [Table of Contents](#table-of-contents)
  - [Project Structure](#project-structure)
  - [Quick Start (Prebuilt App)](#quick-start-prebuilt-app)
  - [Build and Run](#build-and-run)
    - [1. Requirements and Dependencies](#1-requirements-and-dependencies)
    - [2. Cloning and Submodules](#2-cloning-and-submodules)
    - [3. Building Dependencies (lib/)](#3-building-dependencies-lib)
    - [4. Building the Project](#4-building-the-project)
    - [5. Finding Devices and Running](#5-finding-devices-and-running)
    - [6. Visualizing Received Samples](#6-visualizing-received-samples)
  - [Practice Works](#practice-works)
  - [What Was Done](#what-was-done)
    - [Week 9](#week-9)
    - [Week 10](#week-10)
    - [Week 11](#week-11)
    - [Week 12](#week-12)
    - [Week 13](#week-13)
    - [Week 14](#week-14)
    - [Week 15](#week-15)
  - [Result of WEEK-15](#result-of-week-15)
  - [License](#license)
  - [Glossary](#glossary)

---

## Project Structure

```text
SDR_practic/
├── docs/
├── gui/
├── include/
├── lib/
├── src/
├── test/
├── CMakeLists.txt
├── LICENSE
├── build_libs.sh
├── package.sh
├── run.sh
├── README.md
└── README.en.md
```

* **`docs/`** - lab reports, documentation, and plots.
* **`gui/`** - live signal analyzer built with Dear ImGui + ImPlot (`sdr_gui`).
* **`include/`** - header files with configuration and module interfaces.
* **`lib/`** - third-party libraries and submodules (`SoapySDR`, `SoapyPlutoSDR`, `libiio`, `libad9361-iio`).
* **`src/`** - C++ source files (`tx_main.cpp`, `rx_main.cpp`, `sdr_device.cpp`, `tx_signal.cpp`, `rx_dsp.cpp`).
* **`test/`** - Python scripts and compact real over-the-air test captures (`sample_qpsk.pcm`, `sample_bpsk.pcm`).
* **`CMakeLists.txt`** - main CMake build configuration.
* **`build_libs.sh`** - script that builds `lib/` dependencies into local `install/` directories.
* **`package.sh`** - script that packages `dist/plutosdr-linux-x86_64.tar.gz`.
* **`run.sh`** - unified launcher for simultaneous TX and RX (`./run.sh` or `./run.sh <tx_uri> <rx_uri>`).

---

## Quick Start (Prebuilt App)

If you want to test without compiling from source, download `plutosdr-linux-x86_64.tar.gz` from **Releases** or **Actions -> Artifacts** (Linux x86_64):

```bash
tar -xzf plutosdr-linux-x86_64.tar.gz
cd plutosdr-linux-x86_64

# 1. Offline test without PlutoSDR hardware (opens QPSK capture with "SDR_Hello"):
./sdr_gui

# 2. Offline BPSK test:
./sdr_gui samples/sample_bpsk.pcm --week 15 --bpsk --offset 2808 --length 4390

# 3. Live run with two connected ADALM-Pluto boards (auto-detects USB URIs):
./run.sh
```

If runtime SDL2/USB libraries are missing on your system:
```bash
sudo apt install -y libsdl2-2.0-0 libusb-1.0-0 libgl1
```

---

## Build and Run

### 1. Requirements and Dependencies

To build and run with **Adalm-Pluto SDR**, you need a C++ compiler (`g++`), CMake, USB/IIO libraries, SDL2/OpenGL for the GUI, and Python for offline plotting.

Install system packages on Ubuntu / Debian:

```bash
sudo apt update
sudo apt install -y build-essential cmake git \
    libusb-1.0-0-dev libxml2-dev libbison-dev flex libcdk5-dev \
    libavahi-common-dev libavahi-client-dev libaio-dev \
    libsdl2-dev libgl-dev \
    python3-numpy python3-matplotlib python3-tk
```

Why Linux is used: Windows installs its own drivers for PlutoSDR, which prevents `libusb` from claiming the USB interface cleanly, especially when two PlutoSDR devices are connected at the same time.

---

### 2. Cloning and Submodules

Initialize all submodules (`lib/` and `gui/third_party/` - `imgui`, `implot`):

```bash
git clone --recursive <YOUR_REPO_URL>

# Or if already cloned without --recursive:
git submodule update --init --recursive
```

`./build_libs.sh` also runs `git submodule update --init --recursive` automatically if submodules are missing.

---

### 3. Building Dependencies (lib/)

Build all 4 SDR libraries into local `install/` directories:

```bash
./build_libs.sh
```

---

### 4. Building the Project

Build `main_tx`, `main_rx`, and `sdr_gui`:

```bash
mkdir -p build
cd build
cmake ..
make -j$(nproc)
cd ..
```

---

### 5. Finding Devices and Running

List connected Adalm-Pluto devices:

```bash
SoapySDRUtil --find="driver=plutosdr"
# or
iio_info -s
```

Run transmitter and receiver together via [run.sh](run.sh). With no arguments it auto-detects two USB PlutoSDRs, or you can pass both device addresses explicitly (IP or USB URI):

```bash
# Auto-detect 2 PlutoSDRs:
./run.sh

# Explicit URIs:
./run.sh 192.168.2.1 192.168.3.1
./run.sh 3.2.5 6.2.5
```

---

### 6. Visualizing Received Samples and Offline Testing

Received samples are saved to `pluto1.pcm` (**CS16** format - interleaved 16-bit signed integers `Real (I)` and `Imag (Q)`). For testing without hardware, real over-the-air captures [test/sample_qpsk.pcm](test/sample_qpsk.pcm) and [test/sample_bpsk.pcm](test/sample_bpsk.pcm) are included:

```bash
# Open real QPSK test capture ("SDR_Hello"):
./build/sdr_gui test/sample_qpsk.pcm --week 15 --offset 3466 --length 4390

# Open real BPSK test capture ("SDR_Hello"):
./build/sdr_gui test/sample_bpsk.pcm --week 15 --bpsk --offset 2808 --length 4390

# Or inspect your own capture / Python plot:
./build/sdr_gui pluto1.pcm
python3 test/test_success.py
```

To build the portable archive `dist/plutosdr-linux-x86_64.tar.gz` locally, run `./package.sh`.

---

## Practice Works

| # | Practice Work | Report | Status |
|:-:|---------------|:------:|:------:|
| **1** | Adalm-Pluto SDR Architecture. GNU Radio. Building a Radio Receiver | [practice_1](docs/practice_1) | **Done** |
| **2** | GNU Radio. Spectrum Analysis and Wi-Fi Traffic | [practice_2](docs/practice_2) | **Done** |
| **3** | SoapySDR and libiio Basics. Device Initialization and IQ Buffer Reading | [practice_3_4](docs/practice_3_4) | **Done** |
| **4** | IQ Buffer Streaming and Visualization | [practice_3_4](docs/practice_3_4) | **Done** |
| **5** | Two-SDR Sample Transmission and Reception (`TX -> RX`) | [practice_5](docs/practice_5) | **Done** |
| **6-7** | Architecture Refactoring, BPSK, Convolution, and ImGui Live Analyzer | [practice_6_7](docs/practice_6_7) | **Done** |
| **8** | Transmitter (`BPSK / QPSK`, upsampling, convolution) and GUI Updates | [practice_8](docs/practice_8) | **Done** |
| **9** | Receiver: Matched Filter, Symbol Selection, and Eye Diagram | [practice_9](docs/practice_9) | **Done** |
| **10** | Symbol Sample Visualization and ImGui Enhancements for Adalm-Pluto | [practice_10](docs/practice_10) | **Done** |
| **11** | Receiver: Symbol Timing Synchronization (Gardner TED) | [practice_11](docs/practice_11) | **Done** |
| **12** | Receiver: Linear Interpolation and Drift Tracking | [practice_12](docs/practice_12) | **Done** |
| **13** | Receiver: Coarse Frequency Synchronization (CFO) | [practice_13](docs/practice_13) | **Done** |
| **14** | Receiver: Frequency Synchronization and Costas Loop | [practice_14](docs/practice_14) | **Done** |
| **15** | End2end: Text, File, and Image Transmission & Reception | [practice_15](docs/practice_15) | **Done** |

---

## What Was Done

### Week 9
- Added the receiver DSP module ([src/rx_dsp.cpp](src/rx_dsp.cpp)): 10-tap rectangular matched filter, symbol sample selection (`offset 0..9`), and `Auto Offset` by max energy in the visible window.
- Added matched filter toggle, symbol marker overlays on the `I/Q` plot, a `1:1` constellation, a separate Eye Diagram plot, live RX gain slider, and `QPSK / BPSK` button in [gui/sdr_gui.cpp](gui/sdr_gui.cpp).

### Week 10
- Added offset energy profiling across `0..9` (`compute_offset_energies` in [src/rx_dsp.cpp](src/rx_dsp.cpp)), an Offset Energy bar chart, and `Auto-track Offset` mode in [gui/sdr_gui.cpp](gui/sdr_gui.cpp).
- Added `Q` channel symbol markers, `I / Q` channel switch for the Eye Diagram, axis auto-fit, in-GUI `.pcm` / URI source switching, and full `RU / EN` localization of live controls.

### Week 11
- Implemented Gardner symbol timing recovery (`gardner_symbol_sync` in [src/rx_dsp.cpp](src/rx_dsp.cpp)) with a PI loop filter (`K1`, `K2`, bandwidth `Bn * Ts`).
- Added the `Gardner Timing Sync` toggle, `Bn * Ts` slider, and `Gardner Timing Offset (p2 * sps)` convergence plot in [gui/sdr_gui.cpp](gui/sdr_gui.cpp).

### Week 12
- Added linear sample interpolation (`sample_at` in [src/rx_dsp.cpp](src/rx_dsp.cpp)) and wrap-around base tracking across `0`/`1` for clock-drift tolerance.
- Added `Linear Interp` checkbox and a toggle between timing offset `p2 * sps` and TED error `e(n)` in [gui/sdr_gui.cpp](gui/sdr_gui.cpp).

### Week 13
- Implemented coarse frequency synchronization in [src/rx_dsp.cpp](src/rx_dsp.cpp): `z^M` FFT-based CFO estimation (`estimate_coarse_freq_offset`) and complex mixing correction (`apply_coarse_freq_sync`).
- Added `Coarse Freq Sync` toggle, `CFO (Hz)` slider, `Estimate CFO (FFT)` button, and `CFO Spectrum (z^M)` plot in [gui/sdr_gui.cpp](gui/sdr_gui.cpp).

### Week 14
- Implemented a `BPSK / QPSK` Costas Loop (`apply_costas_loop` in [src/rx_dsp.cpp](src/rx_dsp.cpp)) with a PI loop filter to lock carrier phase into 2 or 4 constellation clusters.
- Added Costas controls, phase plot, windowed DSP processing, and a 4M-sample `pluto1.pcm` cap in [gui/sdr_gui.cpp](gui/sdr_gui.cpp), plus automatic PlutoSDR detection in [run.sh](run.sh).

### Week 15
- Added Barker-13 framing, length header, 2-byte checksum (`XOR + SUM`), and live text updates in [src/tx_signal.cpp](src/tx_signal.cpp) and [src/tx_main.cpp](src/tx_main.cpp).
- Implemented bit slicing, Costas phase ambiguity resolution (`0/90/180/270`), automatic saving of valid frames to `rx_decoded.txt`, and `Send Once` / `Hold to Send` / `Continuous TX` controls in [src/rx_dsp.cpp](src/rx_dsp.cpp) and [gui/sdr_gui.cpp](gui/sdr_gui.cpp).

---

## Result of WEEK-15

- The full end-to-end TX -> RX chain from bits and modulation through synchronization to decoded payload runs inside `sdr_gui`.

<p align="center">
  <img src="docs/images/practice_15_1.png" alt="Result of WEEK-15" width="750">
</p>
<p align="center">
  <img src="docs/images/practice_15.gif" alt="Animation of WEEK-15" width="750">
</p>
<p align="center">
  <img src="docs/images/practice_15_bpsk.png" alt="Result of WEEK-15 in BPSK mode (2 points on I axis)" width="750">
</p>
- Detailed reports and plots are available in [docs/README.en.md](docs/README.en.md).

---

## License

This project's own code is licensed under the [MIT License](LICENSE). Third-party libraries in `lib/` and `gui/third_party/` remain under their respective licenses (`LGPL-2.1`, `BSL-1.0`, `MIT`).

---

## Glossary

<details><summary><b>SDR (Software-Defined Radio)</b></summary>

An architecture where signal processing (modulation, filtering, demodulation) runs in software on the host computer, while hardware (Adalm-Pluto) handles RF up/down-conversion and ADC/DAC sampling. Device control and streaming are implemented via SoapySDR on top of libiio and SoapyPlutoSDR.

</details>

<details><summary><b>IQ Samples (Quadrature Components and CS16)</b></summary>

Representation of a complex baseband signal as two orthogonal channels: In-phase (I) and Quadrature (Q). This preserves both amplitude and phase. In this project, each (I, Q) pair is stored and transferred as two consecutive signed 16-bit integers.

</details>

<details><summary><b>Bit Generator</b></summary>

The first stage of the transmitter that produces a stream of zeros and ones. It takes a text payload string, splits each character into 8 individual bits (MSB first), and repeats it to fill the required burst length.

</details>

<details><summary><b>BPSK (Binary Phase-Shift Keying)</b></summary>

Binary phase modulation where 1 symbol carries 1 bit using a 180-degree phase shift. Each bit maps along the I axis only (positive amplitude for 1, negative for 0), while Q stays zero.

</details>

<details><summary><b>QPSK (Quadrature Phase-Shift Keying)</b></summary>

Quadrature phase modulation where 1 symbol carries 2 bits, doubling the bit rate compared to BPSK at the same symbol rate. Bits are taken in pairs: the first sets the sign of I and the second sets the sign of Q, forming four constellation points.

</details>

<details><summary><b>Upsampling</b></summary>

Increasing the sample rate per symbol before pulse shaping. Each complex symbol is placed every 10 positions with 9 zero samples inserted in between, preparing the stream for pulse shaping.

</details>

<details><summary><b>Linear Convolution (Pulse-Shaping Filter)</b></summary>

An operation that shapes each symbol into a smooth pulse. The zero-padded sequence is convolved with a rectangular window of 10 ones, turning each impulse into a flat 10-sample rectangular pulse for clean DAC transmission.

</details>

<details><summary><b>MTU and Buffering (TX/RX Streams)</b></summary>

MTU is the maximum sample block size transferred per driver call. Both TX and RX operate in MTU-sized blocks: the transmitter pre-builds a burst buffer of length MTU, while the receiver reads incoming blocks in a loop and forwards them to the GUI or writes them to disk.

</details>

<details><summary><b>Hardware Timestamping</b></summary>

A mechanism for scheduling transmission relative to the PlutoSDR's internal hardware clock. The transmitter reads the RX stream timestamp and schedules each TX burst a few milliseconds in the future, also embedding the timestamp into the packet header.

</details>

<details><summary><b>Constellation and Synchronization</b></summary>

An I/Q scatter plot used to evaluate modulation and reception quality. Ideally BPSK forms 2 points and QPSK forms 4 points. Because two separate PlutoSDR boards have slightly different crystal oscillators, the constellation continuously rotates until frequency and symbol synchronization are applied on the receiver.

</details>

<details><summary><b>Matched Filter</b></summary>

A receiver filter whose impulse response matches the transmitted pulse shape (in this project, a 10-sample rectangular window). It averages out noise within each symbol and turns flat rectangular pulses into clear peaks whose tops mark the optimal symbol sampling points.

</details>

<details><summary><b>Eye Diagram</b></summary>

A plot created by overlaying consecutive 2-symbol segments of the filtered signal on top of one another. When timing and filtering are tuned properly, a wide open "eye" (diamond-shaped for a rectangular filter) appears between transitions, showing low inter-symbol interference at the sampling instant.

</details>

<details><summary><b>Symbol Timing Synchronization and Gardner TED</b></summary>

A feedback loop that automatically locates the optimal symbol sampling instant (the peak of each matched-filtered pulse). The Gardner Timing Error Detector evaluates timing error from three samples per symbol (previous, midpoint, and current), and a PI loop filter steers the fractional sampling offset to the center of the eye opening.

</details>

<details><summary><b>Linear Sample Interpolation</b></summary>

Computing the signal amplitude at a fractional position between two adjacent ADC samples. Because the true symbol peak may lie between integer sample indices, linear interpolation removes integer-step quantization jitter and keeps the Gardner loop locked under small clock-rate drift.

</details>

<details><summary><b>Coarse Frequency Synchronization (CFO and FFT)</b></summary>

Initial estimation and compensation of the carrier frequency mismatch between transmitter and receiver. Raising the complex baseband signal to power 2 (BPSK) or 4 (QPSK) strips the modulation to reveal a tone at a multiple of the offset; an FFT peak search finds that offset and mixes the stream back to baseband before matched filtering.

</details>

<details><summary><b>Costas Loop</b></summary>

A phase-locked loop that stops residual constellation rotation and aligns carrier phase. On each symbol it measures the phase error relative to the target constellation axes (for BPSK or QPSK) and drives a loop filter so the constellation settles into 2 sharp points for BPSK or 4 sharp points for QPSK.

</details>

<details><summary><b>Barker-13 Preamble</b></summary>

A known 13-bit synchronization sequence (1111100110101) placed at the start of every transmitted frame. Correlating received bits against Barker-13 both locates the exact start of the payload and resolves the Costas loop phase ambiguity (0, 90, 180, or 270 degrees).

</details>

<details><summary><b>End2end Pipeline and Checksum (CRC)</b></summary>

The complete TX-to-RX data chain: the transmitter packs text into a framed burst (warmup bits, Barker-13, length header, payload bytes, and a 2-byte checksum), sends it over the air, and the receiver synchronizes, demodulates, verifies the checksum, and decodes the original text back. The checksum prevents random channel noise from being accepted as a valid message.

</details>
