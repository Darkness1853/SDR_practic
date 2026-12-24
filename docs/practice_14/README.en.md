<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practice 14 - Receiver: Frequency Synchronization and Costas Loop

Implemented a `BPSK / QPSK` Costas Loop in [rx_dsp.cpp](src/rx_dsp.cpp), added controls and phase plotting in [sdr_gui.cpp](gui/sdr_gui.cpp), optimized windowed DSP processing, and added automatic PlutoSDR discovery to [run.sh](run.sh).

What was done:
- Costas Loop (`apply_costas_loop`) - in [rx_dsp.cpp](src/rx_dsp.cpp) computes per-symbol phase error (`I * Q` for BPSK, `sign(I) * Q - sign(Q) * I` for QPSK) and drives a PI loop filter to lock the constellation into 2 (BPSK) or 4 (QPSK) clusters.
- ImGui controls - added `Costas Loop` toggle, `Costas BW` slider, offline `QPSK / BPSK` mode switch, and a phase tracking plot.
- Performance and launch - switched DSP processing to the active window only, capped `pluto1.pcm` recording at 4M samples (~16 MB), and added automatic 2-device PlutoSDR detection to [run.sh](run.sh).

## Result

<p align="center">
  <img src="../images/practice_14_1.png" alt="Week 14 Result" width="700">
</p>
<p align="center">
  <img src="../images/practice_14.gif" alt="Week 14 Animation" width="700">
</p>
