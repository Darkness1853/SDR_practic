# Практика 5 - Потоковая передача периодических импульсов между двумя Pluto SDR

Удалось перенести проект на C++17, разделить передатчик ([tx_main.cpp](src/tx_main.cpp)) и приёмник ([rx_main.cpp](src/rx_main.cpp)) на два отдельных процесса для одновременной работы двух плат Adalm-Pluto SDR (`TX -> RX`) и настроить потоковую передачу периодических импульсов с записью в файл `pluto1.pcm`. Визуализация выполнена через [test_success.py](test/test_success.py).

## Запуск

```bash
./run.sh 3.2.5 6.2.5
python3 test/test_success.py
```

## Результат

<p align="center">
  <img src="../images/practice_5_1.png" alt="Общий вид принятого сигнала" width="500">
</p>

<p align="center">
  <img src="../images/practice_5_2.jpg" alt="Увеличенный участок периодических импульсов" width="500">
</p>

<p align="center">
  <img src="../images/practice_5_3.jpg" alt="Группа периодических импульсов" width="500">
</p>

<p align="center">
  <img src="../images/practice_5_4.jpg" alt="Детальный вид отдельных импульсов I и Q" width="500">
</p>
