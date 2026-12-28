<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practices 3-4 - SoapySDR and libiio Basics. Device Initialization and IQ Buffer Reading

Built and ran the baseline SDR code on a single PlutoSDR (`TX -> RX`) and visualized received samples with [test_success.py](test/test_success.py).

Added functionality:
- Programmatic SDR control and IQ buffer handling - opens RX and TX channels on a single board, configures carrier frequency, sample rate, and gains, then reads digital IQ samples from the buffer, saves them to disk, and plots the result.

<p align="center">
  <img src="../images/practice_3_2.png" alt="Console output of PlutoSDR init and MTU 1920 buffer" width="500">
</p>

<p align="center">
  <img src="../images/practice_3_1.png" alt="I and Q quadrature visualization" width="500">
</p>
