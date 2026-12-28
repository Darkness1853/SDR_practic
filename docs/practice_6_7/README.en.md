<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practices 6-7 - Code Refactoring, BPSK/QPSK Modulation, Convolution, and ImGui Live Viewer

Split the project into modular components, implemented digital modulation with pulse-shaping convolution ([tx_signal.cpp](src/tx_signal.cpp)), and built a live ImGui interface ([sdr_gui.cpp](gui/sdr_gui.cpp)) that receives IQ samples in the background and plots waveforms and constellations in real time.

Added functionality:
- Bit generator - converts a given text string into a sequence of zeros and ones.
- Digital modulation (BPSK and QPSK) - maps bits onto complex symbols in the `I/Q` plane (1 bit per symbol along `I` in BPSK, or 2 bits per symbol along `I` and `Q` in QPSK).
- Upsampling - inserts zeros between symbols, expanding each symbol to 10 samples.
- Linear convolution - convolves the upsampled stream with a rectangular window to produce flat rectangular pulses before transmission.
- Live visualization (GUI) - receives IQ samples from SDR in a background thread (or loads a recorded file), saves the stream, and renders real-time `I/Q` waveforms and constellation plots.

## Result

<p align="center">
  <img src="../images/practice_6_1.png" alt="sdr_gui live view: I/Q waveform and constellation (1)" width="500">
</p>

<p align="center">
  <img src="../images/practice_6_2.png" alt="sdr_gui live view: I/Q waveform and constellation (2)" width="500">
</p>
