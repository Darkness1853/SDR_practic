<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practice 13 - Receiver: Coarse Frequency Synchronization (CFO)

Implemented coarse carrier frequency offset (CFO) estimation and compensation in [rx_dsp.cpp](src/rx_dsp.cpp) with controls and spectrum visualization in [sdr_gui.cpp](gui/sdr_gui.cpp).

What was done:
- `z^M` spectrum CFO estimation - `estimate_coarse_freq_offset` in [rx_dsp.cpp](src/rx_dsp.cpp) raises the complex baseband signal to power `M` (2 for BPSK, 4 for QPSK), computes a radix-2 FFT (`fft_radix2`), locates the spectral peak, and divides by `M`.
- Frequency offset correction - `apply_coarse_freq_sync` mixes the incoming `I/Q` stream by the opposite complex exponential before matched filtering.
- ImGui controls and spectrum - added `Coarse Freq Sync` toggle, `CFO (Hz)` slider, `Estimate CFO (FFT)` button, and `CFO Spectrum (z^M)` plot.

## Result

<p align="center">
  <img src="../images/practice_13_1.png" alt="Week 13 Result" width="700">
</p>
<p align="center">
  <img src="../images/practice_13.gif" alt="Week 13 Animation" width="700">
</p>
