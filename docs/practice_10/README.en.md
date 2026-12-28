<p align="right"><b>Language / Язык:</b> <a href="README.md">Русский</a> | English</p>

# Practice 10 - Symbol Sample Visualization and ImGui Enhancements for Adalm-Pluto

Extended receiver analysis in [rx_dsp.cpp](src/rx_dsp.cpp) and upgraded the ImGui interface in [sdr_gui.cpp](gui/sdr_gui.cpp) for smoother operation with both live Adalm-Pluto streams and `.pcm` recordings.

What was done:
- Offset energy profile - `compute_offset_energies` in [rx_dsp.cpp](src/rx_dsp.cpp) computes average symbol energy for each offset `0..9` and plots it as a dedicated bar chart in the GUI.
- Auto-track offset - mode that keeps the optimal symbol offset updated automatically for the active window.
- Dual-channel symbols and eye diagram - added `Q` symbol markers on the time-domain plot, an `I / Q` channel switch for the Eye Diagram, and an `Auto` axis fit button.
- In-GUI source switcher - input field for a `.pcm` path or Adalm-Pluto URI with an `Open` button in the sidebar, plus full `RU / EN` translation for all live-mode controls.

## Result

<p align="center">
  <img src="../images/practice_10_1.png" alt="Week 10 Result" width="700">
</p>
<p align="center">
  <img src="../images/practice_10.gif" alt="Week 10 Animation" width="700">
</p>
