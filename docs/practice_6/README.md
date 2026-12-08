# Практика 6 - Рефакторинг кода, свертка и вывод сигнала в ImGui

Удалось разделить код на модули, добавить BPSK-модуляцию со сверткой ([tx_signal.cpp](src/tx_signal.cpp)) и сделать интерфейс на ImGui ([sdr_gui.cpp](gui/sdr_gui.cpp)), который в фоне принимает сигнал с PlutoSDR и сразу рисует график I/Q и созвездие.

Добавленные функции:
- `open_pluto_device` / `configure_channel` - инициализация и настройка каналов PlutoSDR
- `encode_text_to_bits` - перевод строки в биты
- `modulate_bpsk` - маппинг битов в символы `±A`
- `convolve_upsampled` - апсемплинг (`sps = 10`) и свертка
- `rx_worker` - фоновый прием в буфер и запись в `pluto1.pcm`

```cpp
std::vector<std::complex<int16_t>> modulate_bpsk(const std::vector<uint8_t> &bits, int16_t amplitude)
{
    std::vector<std::complex<int16_t>> symbols(bits.size());
    for (size_t i = 0; i < bits.size(); ++i) {
        const int16_t i_val = bits[i] ? static_cast<int16_t>(-amplitude) : amplitude;
        symbols[i] = std::complex<int16_t>(i_val, 0);
    }
    return symbols;
}
```

```cpp
for (size_t n = 0; n < total_samples; ++n) {
    int32_t acc_i = 0, acc_q = 0;
    const size_t k_max = std::min(kernel.size(), n + 1);
    for (size_t k = 0; k < k_max; ++k) {
        const auto &sample = upsampled[n - k];
        acc_i += static_cast<int32_t>(sample.real()) * kernel[k];
        acc_q += static_cast<int32_t>(sample.imag()) * kernel[k];
    }
    shaped[n] = std::complex<int16_t>(static_cast<int16_t>(acc_i), static_cast<int16_t>(acc_q));
}
```

## Результат

<p align="center">
  <img src="../images/practice_6_1.png" alt="Просто картинка" width="500">
</p>

<p align="center">
  <img src="../images/practice_6_2.png" alt="Просто картинка" width="500">
</p>
