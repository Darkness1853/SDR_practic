# Практика 5 - Потоковая передача периодических импульсов между двумя Pluto SDR

Удалось переписать проект на C++, разделить передатчик ([tx_main.cpp](src/tx_main.cpp)) и приёмник ([rx_main.cpp](src/rx_main.cpp)) на два процесса для работы с двумя платами Adalm-Pluto SDR и настроить потоковую передачу периодических импульсов с записью в файл `pluto1.pcm`. Графики построены через [test_success.py](test/test_success.py).

Добавленные функции:
- `open_tx_device` / `open_rx_device` - открытие PlutoSDR (`direct=1`, `timestamp_every=1920`)
- `fill_pulse_iq` - формирование импульса в буфере `I/Q`
- `write_tx_timestamp` - запись метки времени передачи (`SOAPY_SDR_HAS_TIME`)

```cpp
if (i % TX_EVERY_N == 0) {
    long long tx_time = time_ns + TX_DELAY_NS;
    write_tx_timestamp(tx_buf, tx_time);
    int tx_flags = SOAPY_SDR_HAS_TIME | SOAPY_SDR_END_BURST;
    dev->writeStream(tx_stream, tx_buffs, tx_mtu, tx_flags, tx_time, TIMEOUT_US);
}
```

## Результат

<p align="center">
  <img src="../images/practice_5_1.png" alt="Просто картинка" width="500">
</p>

<p align="center">
  <img src="../images/practice_5_2.jpg" alt="Просто картинка" width="500">
</p>

<p align="center">
  <img src="../images/practice_5_3.jpg" alt="Просто картинка" width="500">
</p>

<p align="center">
  <img src="../images/practice_5_4.jpg" alt="Просто картинка" width="500">
</p>
