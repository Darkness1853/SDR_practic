#include "tx_signal.hpp"

#include <algorithm>

std::vector<uint8_t> encode_text_to_bits(const std::string &text, size_t total_bits)
{
    std::vector<uint8_t> bits(total_bits, 0);
    if (text.empty()) {
        return bits;
    }

    for (size_t i = 0; i < total_bits; ++i) {
        const size_t ch_idx = (i / 8) % text.size();
        const int bit_pos = 7 - static_cast<int>(i % 8);
        bits[i] = static_cast<uint8_t>((static_cast<uint8_t>(text[ch_idx]) >> bit_pos) & 1U);
    }
    return bits;
}

std::vector<uint8_t> build_frame_bits(const std::vector<uint8_t> &payload, size_t total_bits)
{
    static const uint8_t barker13[13] = {1, 1, 1, 1, 1, 0, 0, 1, 1, 0, 1, 0, 1};
    std::vector<uint8_t> frame;
    frame.reserve(64 + payload.size() * 8);

    // Warmup alternating bits so Gardner and Costas lock before Barker-13
    for (int i = 0; i < 16; ++i) {
        frame.push_back(static_cast<uint8_t>(i & 1));
    }
    for (int i = 0; i < 13; ++i) {
        frame.push_back(barker13[i]);
    }

    const uint8_t len_byte = static_cast<uint8_t>(std::min<size_t>(payload.size(), 255));
    uint8_t crc_xor = len_byte;
    uint8_t crc_sum = len_byte;
    for (int b = 7; b >= 0; --b) {
        frame.push_back(static_cast<uint8_t>((len_byte >> b) & 1U));
    }
    for (size_t i = 0; i < len_byte; ++i) {
        const uint8_t byte_val = payload[i];
        crc_xor ^= byte_val;
        crc_sum = static_cast<uint8_t>(crc_sum + byte_val + i + 1);
        for (int b = 7; b >= 0; --b) {
            frame.push_back(static_cast<uint8_t>((byte_val >> b) & 1U));
        }
    }
    for (int b = 7; b >= 0; --b) {
        frame.push_back(static_cast<uint8_t>((crc_xor >> b) & 1U));
    }
    for (int b = 7; b >= 0; --b) {
        frame.push_back(static_cast<uint8_t>((crc_sum >> b) & 1U));
    }

    std::vector<uint8_t> bits(total_bits, 0);
    if (frame.empty()) {
        return bits;
    }
    for (size_t i = 0; i < total_bits; ++i) {
        bits[i] = frame[i % frame.size()];
    }
    return bits;
}

std::vector<std::complex<int16_t>> modulate_bpsk(const std::vector<uint8_t> &bits, int16_t amplitude)
{
    std::vector<std::complex<int16_t>> symbols(bits.size());
    for (size_t i = 0; i < bits.size(); ++i) {
        const int16_t i_val = bits[i] ? amplitude : static_cast<int16_t>(-amplitude);
        symbols[i] = std::complex<int16_t>(i_val, 0);
    }
    return symbols;
}

std::vector<std::complex<int16_t>> modulate_qpsk(const std::vector<uint8_t> &bits, int16_t amplitude)
{
    const size_t num_symbols = (bits.size() + 1) / 2;
    std::vector<std::complex<int16_t>> symbols(num_symbols);
    for (size_t i = 0; i < num_symbols; ++i) {
        const uint8_t bit_i = bits[2 * i];
        const uint8_t bit_q = (2 * i + 1 < bits.size()) ? bits[2 * i + 1] : 0;
        const int16_t i_val = bit_i ? amplitude : static_cast<int16_t>(-amplitude);
        const int16_t q_val = bit_q ? amplitude : static_cast<int16_t>(-amplitude);
        symbols[i] = std::complex<int16_t>(i_val, q_val);
    }
    return symbols;
}

std::vector<std::complex<int16_t>> convolve_upsampled(
    const std::vector<std::complex<int16_t>> &symbols,
    size_t sps,
    const std::vector<int16_t> &kernel)
{
    const size_t total_samples = symbols.size() * sps;
    std::vector<std::complex<int16_t>> upsampled(total_samples, std::complex<int16_t>(0, 0));
    for (size_t i = 0; i < symbols.size(); ++i) {
        upsampled[i * sps] = symbols[i];
    }

    std::vector<std::complex<int16_t>> shaped(total_samples, std::complex<int16_t>(0, 0));
    for (size_t n = 0; n < total_samples; ++n) {
        int32_t acc_i = 0;
        int32_t acc_q = 0;
        const size_t k_max = std::min(kernel.size(), n + 1);
        for (size_t k = 0; k < k_max; ++k) {
            const auto &sample = upsampled[n - k];
            acc_i += static_cast<int32_t>(sample.real()) * kernel[k];
            acc_q += static_cast<int32_t>(sample.imag()) * kernel[k];
        }
        shaped[n] = std::complex<int16_t>(static_cast<int16_t>(acc_i), static_cast<int16_t>(acc_q));
    }
    return shaped;
}

void build_tx_burst(
    std::vector<int16_t> &out_buf,
    size_t mtu,
    const std::string &payload,
    int16_t amplitude,
    size_t sps,
    ModulationMode mode)
{
    const size_t num_symbols = (mtu + sps - 1) / sps;
    const size_t bits_per_symbol = (mode == ModulationMode::QPSK) ? 2 : 1;
    const std::vector<uint8_t> payload_bytes(payload.begin(), payload.end());
    const auto bits = build_frame_bits(payload_bytes, num_symbols * bits_per_symbol);
    const auto symbols = (mode == ModulationMode::QPSK)
        ? modulate_qpsk(bits, amplitude)
        : modulate_bpsk(bits, amplitude);
    const std::vector<int16_t> rect_kernel(sps, 1);
    const auto shaped = convolve_upsampled(symbols, sps, rect_kernel);

    for (size_t i = 0; i < mtu; ++i) {
        out_buf[2 * i]     = shaped[i].real();
        out_buf[2 * i + 1] = shaped[i].imag();
    }

    for (size_t i = 0; i < 2; ++i) {
        out_buf[i] = static_cast<int16_t>(0xffff);
        out_buf[10 + i] = static_cast<int16_t>(0xffff);
    }
}

void write_tx_timestamp(std::vector<int16_t> &buf, long long tx_time)
{
    for (size_t i = 0; i < 8; ++i) {
        uint8_t byte_val = static_cast<uint8_t>((tx_time >> (i * 8)) & 0xff);
        buf[2 + i] = static_cast<int16_t>(byte_val << 4);
    }
}
