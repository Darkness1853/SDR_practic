#pragma once

#include <cstddef>
#include <cstdint>

enum class ModulationMode {
    BPSK,
    QPSK,
};

struct SdrConfig {
    double sample_rate      = 1e6;
    double tx_freq          = 800e6;
    double rx_freq          = 800e6;
    double clock_rx_freq    = 850e6;
    double tx_gain          = 89.0;
    double rx_gain          = 65.0;
    int16_t pulse_i         = 1500 << 4;
    int16_t pulse_q         = 1500 << 4;
    size_t sps              = 10;
    ModulationMode modulation = ModulationMode::QPSK;
    const char *tx_payload  = "SDR_Hello";
    size_t tx_packets       = 2000;
    size_t rx_packets       = 2500;
    size_t tx_every_n       = 6;
    long long tx_delay_ns   = 20LL * 1000 * 1000;
    long timeout_us         = 400000;
    const char *out_file    = "pluto1.pcm";
};
