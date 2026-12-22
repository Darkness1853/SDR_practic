<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practice 8 - Transmitter (BPSK/QPSK, Upsampling, Convolution) and GUI Improvements

Added QPSK modulation to the transmitter ([tx_signal.cpp](src/tx_signal.cpp), [tx_main.cpp](src/tx_main.cpp)), along with a live RX gain slider, a `QPSK / BPSK` mode button, and an `RU / EN` language toggle in the GUI ([sdr_gui.cpp](gui/sdr_gui.cpp)).

What was done:
- Added QPSK modulation - groups bits in pairs to drive both `I` and `Q` axes using unified mapping (`1 -> +A`, `0 -> -A`).
- Added live `BPSK / QPSK` switching from the GUI button and transmitter CLI flags.
- Added a real-time RX gain slider to avoid ADC clipping at short range and boost signal when moving antennas apart.
- Fixed running on mixed PlutoSDR firmwares (automatic fallback to `direct=0` when `direct=1` is unsupported) and added clean `Ctrl+C` shutdown for both processes.
