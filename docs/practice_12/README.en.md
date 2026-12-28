<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practice 12 - Receiver: Linear Interpolation and Drift Tracking (Gardner TED)

Refined the symbol timing recovery loop in [rx_dsp.cpp](src/rx_dsp.cpp) and the ImGui analyzer in [sdr_gui.cpp](gui/sdr_gui.cpp) for sub-sample peak tracking.

What was done:
- Linear sample interpolation - `sample_at` in [rx_dsp.cpp](src/rx_dsp.cpp) interpolates between adjacent samples at fractional positions, eliminating integer-step quantization jitter.
- Continuous drift tracking - wrap-around handling of `p2` across `0` and `1` adjusts the symbol base by `+-sps` so the loop stays locked over long bursts.
- ImGui controls - added the `Linear Interp` checkbox and a toggle for the bottom-right plot between timing offset `p2 * sps` and TED error `e(n)`.

## Result

<p align="center">
  <img src="../images/practice_12_1.png" alt="Week 12 Result" width="700">
</p>
<p align="center">
  <img src="../images/practice_12.gif" alt="Week 12 Animation" width="700">
</p>
