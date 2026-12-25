<p align="right"><b>Язык / Language:</b> Русский | <a href="README.en.md">English</a></p>

# Практика 15 - End2end: передача и прием текста, файла и изображения

Удалось собрать полный сквозной тракт передачи и приема (`End2end`) с кадрированием по коду Баркера-13, проверкой контрольной суммы и декодированием данных в [tx_signal.cpp](src/tx_signal.cpp), [rx_dsp.cpp](src/rx_dsp.cpp), [tx_main.cpp](src/tx_main.cpp) и [sdr_gui.cpp](gui/sdr_gui.cpp).

Что было сделано:
- Кадрирование на передатчике (`build_frame_bits`) - в [tx_signal.cpp](src/tx_signal.cpp) перед данными добавляются 16 выравнивающих бит, 13-битная преамбула Баркера-13, байт длины и байт контрольной суммы XOR; в [tx_main.cpp](src/tx_main.cpp) добавлены флаги `--text` и `--file`, а также смена текста на лету через `/tmp/sdr_tx_text`.
- Демодуляция и декодирование (`decode_end2end`) - в [rx_dsp.cpp](src/rx_dsp.cpp) символы переводятся в биты, проверяются 2/4 фазовых поворота Костаса (`0/180` для BPSK и `0/90/180/270` для QPSK), находится код Баркера-13 и проверяется CRC.
- Панель End2end в ImGui - в [sdr_gui.cpp](gui/sdr_gui.cpp) добавлен вывод статуса Баркера-13, CRC, принятого текста, сохранение в `rx_decoded.bin` и поле отправки текста в Live-режиме.

## Результат

<p align="center">
  <img src="../images/practice_15_1.png" alt="Результат недели 15" width="700">
</p>
<p align="center">
  <img src="../images/practice_15.gif" alt="Анимация недели 15" width="700">
</p>
<p align="center">
  <img src="../images/practice_15_end2end.gif" alt="Анимация End2end приема слова в rx_decoded.txt" width="700">
</p>
