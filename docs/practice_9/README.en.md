<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practice 9 - Receiver: Matched Filter, Symbol Selection, and Eye Diagram

Added receiver DSP processing ([rx_dsp.cpp](src/rx_dsp.cpp)) and integrated it into [sdr_gui.cpp](gui/sdr_gui.cpp) to filter incoming `I/Q` streams, select symbol sampling offsets, and display an Eye Diagram.

What was done:
- Matched filter - convolves the received `I/Q` stream with a 10-sample rectangular window, suppressing noise and highlighting symbol peaks.
- Symbol sample selection - picks every 10th sample with offset `0..9`, while `Auto Offset` picks the max-energy offset in the visible window.
- Eye diagram - added a dedicated plot overlaying 20-sample traces with vertical markers showing the current sampling offset.
- Overlaid selected symbol markers on the `I/Q` waveform alongside a `1:1` constellation plot.

## Result

<p align="center">
  <img src="../images/practice_9_1.png" alt="Week 9 Result" width="700">
</p>
<p align="center">
  <img src="../images/practice_9.gif" alt="Week 9 Animation" width="700">
</p>
