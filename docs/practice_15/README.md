<p align="right"><b>Язык / Language:</b> Русский | <a href="README.en.md">English</a></p>

# Практика 15 - End2end: передача и прием текста, файла и изображения

Удалось собрать полный сквозной тракт передачи и приема (`End2end`) с кадрированием по коду Баркера-13, проверкой контрольной суммы и декодированием данных в [tx_signal.cpp](src/tx_signal.cpp), [rx_dsp.cpp](src/rx_dsp.cpp), [tx_main.cpp](src/tx_main.cpp) и [sdr_gui.cpp](gui/sdr_gui.cpp).

Что было сделано:
- Кадрирование на передатчике (`build_frame_bits`) - в [tx_signal.cpp](src/tx_signal.cpp) перед данными добавляются 16 выравнивающих бит, 13-битная преамбула Баркера-13, байт длины и 2-байтная контрольная сумма (`crc_xor` и позиционная `crc_sum`); в [tx_main.cpp](src/tx_main.cpp) добавлены флаги `--text` и `--file`, а также смена текста на лету через `/tmp/sdr_tx_text`.
- Демодуляция и декодирование (`decode_end2end`) - в [rx_dsp.cpp](src/rx_dsp.cpp) символы переводятся в биты, проверяются 2/4 фазовых поворота Костаса (`0/180` для BPSK и `0/90/180/270` для QPSK), находится код Баркера-13 (порог корреляции `>= 12`) и проверяется 2-байтная контрольная сумма (CRC).
- Панель End2end в ImGui - в [sdr_gui.cpp](gui/sdr_gui.cpp) добавлен вывод статуса Баркера-13, CRC, принятого текста, автоматическое сохранение принятых сообщений в `rx_decoded.txt` и поле отправки текста в Live-режиме.

## Результат

<p align="center">
  <img src="../images/practice_15_1.png" alt="Результат недели 15" width="700">
</p>
<p align="center">
  <img src="../images/practice_15.gif" alt="Анимация недели 15" width="700">
</p>
<p align="center">
  <img src="../images/practice_15_bpsk.png" alt="Результат недели 15 в режиме BPSK (2 точки на оси I)" width="700">
</p>

<p align="center">
  <img src="../images/image.png" alt="Принятые сообщения в rx_decoded.txt" width="750">
</p>

- Получаемые сообщения (текст) записываем в файл rx_decoded.txt.