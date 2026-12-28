<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practice 11 - Receiver: Symbol Timing Synchronization (Gardner TED)

Implemented a symbol timing recovery loop based on the Gardner Timing Error Detector (TED) in [rx_dsp.cpp](src/rx_dsp.cpp) and plotted timing offset convergence in [sdr_gui.cpp](gui/sdr_gui.cpp).

What was done:
- Gardner TED and PI loop filter - `gardner_symbol_sync` in [rx_dsp.cpp](src/rx_dsp.cpp) computes the timing error from three samples per symbol (previous, midpoint, current), filters it with loop gains `K1`, `K2` (`Bn * Ts`), and tracks the fractional offset `p2` in `[0, 1)`.
- ImGui integration - added the `Gardner Timing Sync` toggle, `Bn * Ts` bandwidth slider, and a `Gardner Timing Offset (p2 * sps)` plot tracking convergence onto symbol peaks.

## Result

<p align="center">
  <img src="../images/practice_11_1.png" alt="Week 11 Result" width="700">
</p>
<p align="center">
  <img src="../images/practice_11.gif" alt="Week 11 Animation" width="700">
</p>
