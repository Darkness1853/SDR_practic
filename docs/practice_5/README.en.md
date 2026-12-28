<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practice 5 - Streaming Periodic Pulses Between Two Pluto SDRs

Rewrote the project in C++, split transmitter ([tx_main.cpp](src/tx_main.cpp)) and receiver ([rx_main.cpp](src/rx_main.cpp)) into two separate processes for two Adalm-Pluto SDR boards, and recorded periodic pulse streams to `pluto1.pcm`. Plots generated with [test_success.py](test/test_success.py).

Added functionality:
- Dual-SDR TX/RX separation - transmitter and receiver run as two independent processes across two physical boards.
- Hardware timestamp synchronization - each transmitted burst is scheduled ahead of the receiver's hardware clock, ensuring stable periodic pulse delivery.
- Streaming disk recording - the receiver continuously writes incoming IQ samples to a binary file for offline inspection.

## Result

<p align="center">
  <img src="../images/practice_5_1.png" alt="Full overview of received IQ samples (2 SDRs)" width="500">
</p>

<p align="center">
  <img src="../images/practice_5_2.jpg" alt="Zoomed I/Q pulse burst plot (1)" width="500">
</p>

<p align="center">
  <img src="../images/practice_5_3.jpg" alt="Zoomed I/Q pulse burst plot (2)" width="500">
</p>

<p align="center">
  <img src="../images/practice_5_4.jpg" alt="Zoomed I/Q pulse burst plot (3)" width="500">
</p>
