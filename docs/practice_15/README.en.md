<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practice 15 - End2end: Text, File, and Image Transmission & Reception

Completed the full end-to-end (`End2end`) TX -> RX pipeline with Barker-13 framing, CRC verification, and payload decoding across [tx_signal.cpp](src/tx_signal.cpp), [rx_dsp.cpp](src/rx_dsp.cpp), [tx_main.cpp](src/tx_main.cpp), and [sdr_gui.cpp](gui/sdr_gui.cpp).

What was done:
- TX framing (`build_frame_bits`) - in [tx_signal.cpp](src/tx_signal.cpp) prepends 16 warmup bits, a 13-bit Barker-13 preamble, a 1-byte length header, and an XOR checksum; [tx_main.cpp](src/tx_main.cpp) adds `--text` and `--file` CLI flags plus live text updates via `/tmp/sdr_tx_text`.
- RX demodulation & decoding (`decode_end2end`) - in [rx_dsp.cpp](src/rx_dsp.cpp) slices symbols to bits, resolves Costas phase ambiguity (`0/180` for BPSK, `0/90/180/270` for QPSK) using Barker-13 correlation, and verifies the frame checksum.
- ImGui End2end panel - [sdr_gui.cpp](gui/sdr_gui.cpp) displays Barker-13 lock status, CRC status, decoded text, a `Save to rx_decoded.bin` button, and a live text input box.

## Result

<p align="center">
  <img src="../images/practice_15_1.png" alt="Week 15 Result" width="700">
</p>
<p align="center">
  <img src="../images/practice_15.gif" alt="Week 15 Animation" width="700">
</p>
<p align="center">
  <img src="../images/practice_15_end2end.gif" alt="End2end Word Reception into rx_decoded.txt" width="700">
</p>
