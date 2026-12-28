<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Documentation and Practice Reports - SDR

## Table of Contents

- [Detailed Practice Descriptions](#detailed-practice-descriptions)
  - [Practice 1 - Building a Radio Receiver in GNU Radio](#practice-1---building-a-radio-receiver-in-gnu-radio)
  - [Practice 2 - Spectrum Analysis and Wi-Fi Traffic](#practice-2---spectrum-analysis-and-wi-fi-traffic)
  - [Practices 3-4 - Programmatic Control via SoapySDR and IQ Sample Reading](#practices-3-4---programmatic-control-via-soapysdr-and-iq-sample-reading)
  - [Practice 5 - Streaming Periodic Pulses Between Two Pluto SDRs](#practice-5---streaming-periodic-pulses-between-two-pluto-sdrs)
  - [Practices 6-7 - Architecture Refactoring, Digital Modulation, Convolution, and ImGui Live Analyzer](#practices-6-7---architecture-refactoring-digital-modulation-convolution-and-imgui-live-analyzer)
  - [Practice 8 - Transmitter (BPSK/QPSK, Upsampling, Convolution) and GUI Updates](#practice-8---transmitter-bpskqpsk-upsampling-convolution-and-gui-updates)
  - [Practice 9 - Matched Filter, Symbol Selection, and Eye Diagram](#practice-9---matched-filter-symbol-selection-and-eye-diagram)
  - [Practice 10 - Symbol Sample Visualization and ImGui Enhancements for Adalm-Pluto](#practice-10---symbol-sample-visualization-and-imgui-enhancements-for-adalm-pluto)
  - [Practice 11 - Receiver: Symbol Timing Synchronization (Gardner TED)](#practice-11---receiver-symbol-timing-synchronization-gardner-ted)
  - [Practice 12 - Receiver: Linear Interpolation and Drift Tracking](#practice-12---receiver-linear-interpolation-and-drift-tracking)
  - [Practice 13 - Receiver: Coarse Frequency Synchronization (CFO)](#practice-13---receiver-coarse-frequency-synchronization-cfo)
  - [Practice 14 - Receiver: Frequency Synchronization and Costas Loop](#practice-14---receiver-frequency-synchronization-and-costas-loop)
  - [Practice 15 - End2end: Text, File, and Image Transmission & Reception](#practice-15---end2end-text-file-and-image-transmission--reception)

---

## Detailed Practice Descriptions

### Practice 1 - Building a Radio Receiver in GNU Radio

<details><summary>Task Details</summary>

- **Goal:** get familiar with SDR architecture, **GNU Radio Companion**, and the **Adalm-Pluto SDR** board.
- **Result:** built a commercial-band WFM broadcast receiver (87.5-108 MHz) with channel filtering, resampling, and audio playback.

<p align="center">
  <img src="images/practice_1.png" alt="GNU Radio WFM Flowgraph" width="600">
</p>
<p align="center">
  <img src="images/practice_1_2.jpg" alt="Spectrum and Result" width="600">
</p>

</details>

---

### Practice 2 - Spectrum Analysis and Wi-Fi Traffic

<details><summary>Task Details</summary>

- **Goal:** build a high-frequency receiver and analyze real radio signal activity on the spectrum.
- **Result:** tuned the receiver to 2.412 GHz (Wi-Fi channel 1) and visualized packet energy bursts using a Waterfall Sink.

<p align="center">
  <img src="images/practice_2_1.png" alt="Wi-Fi Signal Spectrum" width="600">
</p>

</details>

---

### Practices 3-4 - Programmatic Control via SoapySDR and IQ Sample Reading

<details><summary>Task Details</summary>

- **Goal:** build and test the instructor's baseline transmitter/receiver code.
- **Implementation:**
  - Device initialization by URI (`usb:`) with direct USB mode and hardware timestamping (`timestamp_every=1920`).
  - Carrier frequency configuration (800 MHz) and sample rate (1 MS/s).
  - Gain configuration: RX Gain (+30 dB), TX Gain (+40 dB).
  - Rectangular pulse transmission scheduled with hardware timestamps (4 ms ahead).
  - Reading IQ buffers of size MTU and saving them to `txdata.pcm`.
- **Result:** verified TX -> RX signal reception via [test/test_success.py](../test/test_success.py).

<p align="center">
  <img src="images/practice_3_1.png" alt="I and Q Visualization" width="600">
</p>

</details>

---

### Practice 5 - Streaming Periodic Pulses Between Two Pluto SDRs

<details><summary>Task Details</summary>

Rewrote the project in C++, split transmitter ([tx_main.cpp](../src/tx_main.cpp)) and receiver ([rx_main.cpp](../src/rx_main.cpp)) into two separate processes for two Adalm-Pluto SDRs, and configured periodic pulse streaming saved to `pluto1.pcm` via [run.sh](../run.sh). Plots generated with [test_success.py](../test/test_success.py).

- **Added functionality:** separate TX and RX execution on two devices, timestamp-synchronized transmission ahead of the RX clock, and continuous binary IQ recording.

<p align="center">
  <img src="images/practice_5_1.png" alt="Full overview of received IQ samples (2 SDRs)" width="600">
</p>
<p align="center">
  <img src="images/practice_5_2.jpg" alt="Zoomed I/Q pulse burst plot (1)" width="600">
</p>
<p align="center">
  <img src="images/practice_5_3.jpg" alt="Zoomed I/Q pulse burst plot (2)" width="600">
</p>
<p align="center">
  <img src="images/practice_5_4.jpg" alt="Zoomed I/Q pulse burst plot (3)" width="600">
</p>

</details>

---

### Practices 6-7 - Architecture Refactoring, Digital Modulation, Convolution, and ImGui Live Analyzer

<details><summary>Task Details</summary>

Split the project into clean modules (`include/`, `src/`, `gui/`), implemented digital modulation with pulse-shaping convolution ([tx_signal.cpp](../src/tx_signal.cpp)), and added a live ImGui signal viewer ([sdr_gui.cpp](../gui/sdr_gui.cpp)) launched via [run.sh](../run.sh) (`rx+gui`, then `tx`).

- **Added functionality:**
  - Bit generator - converts a text string into a stream of zeros and ones.
  - Digital modulation (BPSK and QPSK) - maps bits to complex symbols on the `I/Q` plane (1 or 2 bits per symbol).
  - Upsampling - inserts zeros between symbols, expanding each symbol to 10 samples.
  - Linear convolution - convolves the upsampled stream with a rectangular window to produce flat rectangular pulses.
  - Live visualization (GUI) - receives IQ samples in a background thread (or reads a recorded file) and plots real-time `I/Q` waveforms and constellation diagrams.

<p align="center">
  <img src="images/practice_6_1.png" alt="sdr_gui live view: I/Q waveform and constellation (1)" width="600">
</p>
<p align="center">
  <img src="images/practice_6_2.png" alt="sdr_gui live view: I/Q waveform and constellation (2)" width="600">
</p>

</details>

---

### Practice 8 - Transmitter (BPSK/QPSK, Upsampling, Convolution) and GUI Updates

<details><summary>Task Details</summary>

Added QPSK modulation and live `BPSK / QPSK` switching to the transmitter ([tx_signal.cpp](../src/tx_signal.cpp), [tx_main.cpp](../src/tx_main.cpp)), added an RX gain slider and `RU / EN` toggle in [sdr_gui.cpp](../gui/sdr_gui.cpp), and fixed running across mixed PlutoSDR firmwares.

</details>

---

### Practice 9 - Matched Filter, Symbol Selection, and Eye Diagram

<details><summary>Task Details</summary>

Added the receiver DSP module ([rx_dsp.cpp](../src/rx_dsp.cpp)) and integrated it into [sdr_gui.cpp](../gui/sdr_gui.cpp) to filter incoming IQ streams, select symbol sampling offsets, and display an Eye Diagram.

- **Added functionality:**
  - Matched filter - convolves the received `I/Q` stream with a 10-sample rectangular window, suppressing noise and highlighting symbol peaks.
  - Symbol sample selection - picks every 10th sample (`offset 0..9`) with `Auto Offset` by max energy in the visible window.
  - GUI visualization and controls - matched filter toggle, symbol marker overlays, `1:1` constellation, Eye Diagram plot, live RX gain slider, and `QPSK / BPSK` switcher.

<p align="center">
  <img src="images/practice_9_1.png" alt="Week 9 Result" width="600">
</p>
<p align="center">
  <img src="images/practice_9.gif" alt="Week 9 Animation" width="600">
</p>

</details>

---

### Practice 10 - Symbol Sample Visualization and ImGui Enhancements for Adalm-Pluto

<details><summary>Task Details</summary>

Extended the receiver DSP module ([rx_dsp.cpp](../src/rx_dsp.cpp)) and the ImGui analyzer ([sdr_gui.cpp](../gui/sdr_gui.cpp)) for clearer symbol sample selection and smoother Adalm-Pluto workflow.

- **Added functionality:**
  - Offset energy profile - computes symbol energy for each offset `0..9` and displays an `Offset Energy` bar chart in the GUI.
  - Auto-track offset - automatically keeps the optimal symbol offset for the active window.
  - ImGui enhancements - `Q` channel symbol markers, `I / Q` eye diagram toggle, axis auto-fit button, in-GUI `.pcm` / URI source switcher, and `RU / EN` translation for live controls.

<p align="center">
  <img src="images/practice_10_1.png" alt="Week 10 Result" width="600">
</p>
<p align="center">
  <img src="images/practice_10.gif" alt="Week 10 Animation" width="600">
</p>

</details>

---

### Practice 11 - Receiver: Symbol Timing Synchronization (Gardner TED)

<details><summary>Task Details</summary>

Implemented symbol timing synchronization based on the Gardner Timing Error Detector (TED) in [rx_dsp.cpp](../src/rx_dsp.cpp) and plotted timing offset convergence in [sdr_gui.cpp](../gui/sdr_gui.cpp).

- **Added functionality:**
  - Gardner loop - computes timing error from three samples per symbol, filters it with a PI loop filter (`K1`, `K2`, bandwidth `Bn * Ts`), and tracks fractional offset `p2`.
  - GUI visualization - `Gardner Timing Sync` toggle, `Bn * Ts` slider, and `p2 * sps` convergence plot.

<p align="center">
  <img src="images/practice_11_1.png" alt="Week 11 Result" width="600">
</p>
<p align="center">
  <img src="images/practice_11.gif" alt="Week 11 Animation" width="600">
</p>

</details>

---

### Practice 12 - Receiver: Linear Interpolation and Drift Tracking

<details><summary>Task Details</summary>

Added linear sample interpolation and continuous drift tracking in [rx_dsp.cpp](../src/rx_dsp.cpp), plus a TED error plot in [sdr_gui.cpp](../gui/sdr_gui.cpp).

- **Added functionality:**
  - Linear interpolation - computes fractional sample values between adjacent indices (`sample_at`).
  - Continuous wrap tracking - updates the symbol base by `+-sps` when `p2` wraps across `0` or `1`.
  - GUI visualization - `Linear Interp` toggle and switching the TED plot between `p2 * sps` and `e(n)`.

<p align="center">
  <img src="images/practice_12_1.png" alt="Week 12 Result" width="600">
</p>
<p align="center">
  <img src="images/practice_12.gif" alt="Week 12 Animation" width="600">
</p>

</details>

---

### Practice 13 - Receiver: Coarse Frequency Synchronization (CFO)

<details><summary>Task Details</summary>

Added FFT-based coarse carrier frequency offset (CFO) estimation and correction in [rx_dsp.cpp](../src/rx_dsp.cpp), along with controls and a `z^M` spectrum view in [sdr_gui.cpp](../gui/sdr_gui.cpp).

- **Added functionality:**
  - CFO estimation - raises signal to power `M` (2 for BPSK, 4 for QPSK), computes radix-2 FFT (`fft_radix2`), and finds the spectral peak.
  - Frequency correction - mixes the incoming `I/Q` stream by `-f_cfo` before matched filtering.
  - GUI visualization - `Coarse Freq Sync` toggle, `CFO (Hz)` slider, `Estimate CFO (FFT)` button, and `CFO Spectrum (z^M)` plot.

<p align="center">
  <img src="images/practice_13_1.png" alt="Week 13 Result" width="600">
</p>
<p align="center">
  <img src="images/practice_13.gif" alt="Week 13 Animation" width="600">
</p>

</details>

---

### Practice 14 - Receiver: Frequency Synchronization and Costas Loop

<details><summary>Task Details</summary>

Added a `BPSK / QPSK` Costas Loop in [rx_dsp.cpp](../src/rx_dsp.cpp), switched [sdr_gui.cpp](../gui/sdr_gui.cpp) to windowed DSP processing, and added automatic device discovery in [run.sh](../run.sh).

- **Added functionality:**
  - Costas Loop - removes residual frequency and phase rotation (2 points for BPSK, 4 points for QPSK).
  - Optimization and launch - capped `pluto1.pcm` at 4M samples and added automatic 2-PlutoSDR discovery in `run.sh`.
  - GUI visualization - `Costas Loop` toggle, `Costas BW` slider, `QPSK / BPSK` mode switch, and phase plot.

<p align="center">
  <img src="images/practice_14_1.png" alt="Week 14 Result" width="600">
</p>
<p align="center">
  <img src="images/practice_14.gif" alt="Week 14 Animation" width="600">
</p>

</details>

---

### Practice 15 - End2end: Text, File, and Image Transmission & Reception

<details><summary>Task Details</summary>

Completed the full End2end pipeline with Barker-13 framing, bit demodulation, and payload decoding across [tx_signal.cpp](../src/tx_signal.cpp), [rx_dsp.cpp](../src/rx_dsp.cpp), [tx_main.cpp](../src/tx_main.cpp), and [sdr_gui.cpp](../gui/sdr_gui.cpp).

- **Added functionality:**
  - TX framing - 16 warmup bits, Barker-13 preamble, length header, payload (`--text` / `--file`), and XOR checksum.
  - RX decoding - bit slicing, Costas phase ambiguity resolution (`0/90/180/270`), and CRC check.
  - GUI controls - Barker-13 & CRC status, decoded text display, auto-save to `rx_decoded.txt`, and live text transmission.

<p align="center">
  <img src="images/practice_15_1.png" alt="Week 15 Result" width="600">
</p>
<p align="center">
  <img src="images/practice_15.gif" alt="Week 15 Animation" width="600">
</p>
<p align="center">
  <img src="images/practice_15_bpsk.png" alt="Week 15 Result in BPSK mode (2 points on I axis)" width="600">
</p>

</details>
