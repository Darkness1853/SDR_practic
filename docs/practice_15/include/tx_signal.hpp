#pragma once

#include "sdr_config.hpp"

#include <complex>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

std::vector<uint8_t> encode_text_to_bits(const std::string &text, size_t total_bits);
std::vector<uint8_t> build_frame_bits(const std::vector<uint8_t> &payload, size_t total_bits);
std::vector<std::complex<int16_t>> modulate_bpsk(const std::vector<uint8_t> &bits, int16_t amplitude);
std::vector<std::complex<int16_t>> modulate_qpsk(const std::vector<uint8_t> &bits, int16_t amplitude);
std::vector<std::complex<int16_t>> convolve_upsampled(
    const std::vector<std::complex<int16_t>> &symbols,
    size_t sps,
    const std::vector<int16_t> &kernel);

void build_tx_burst(
    std::vector<int16_t> &out_buf,
    size_t mtu,
    const std::string &payload,
    int16_t amplitude,
    size_t sps,
    ModulationMode mode = ModulationMode::QPSK);
void write_tx_timestamp(std::vector<int16_t> &buf, long long tx_time);
