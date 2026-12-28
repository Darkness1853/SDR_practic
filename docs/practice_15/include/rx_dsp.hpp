#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

void apply_matched_filter(
    const std::vector<float> &in_i,
    const std::vector<float> &in_q,
    size_t sps,
    std::vector<float> &out_i,
    std::vector<float> &out_q);

void sample_symbols(
    const std::vector<float> &in_i,
    const std::vector<float> &in_q,
    size_t sps,
    size_t offset,
    std::vector<float> &sym_i,
    std::vector<float> &sym_q,
    std::vector<float> &sym_idx);

void compute_offset_energies(
    const std::vector<float> &mf_i,
    const std::vector<float> &mf_q,
    size_t sps,
    std::vector<float> &energies,
    size_t start = 0,
    size_t count = 0);

size_t find_best_symbol_offset(
    const std::vector<float> &mf_i,
    const std::vector<float> &mf_q,
    size_t sps,
    size_t start = 0,
    size_t count = 0);

struct TimingSyncResult {
    std::vector<float> sym_i;
    std::vector<float> sym_q;
    std::vector<float> sym_idx;
    std::vector<float> ted_error;
    std::vector<float> timing_offset;
};

void gardner_symbol_sync(
    const std::vector<float> &mf_i,
    const std::vector<float> &mf_q,
    size_t sps,
    TimingSyncResult &out,
    float bn_ts = 0.01f,
    float zeta = 0.707f,
    size_t start_offset = 0,
    bool use_interp = true);

double estimate_coarse_freq_offset(
    const std::vector<float> &in_i,
    const std::vector<float> &in_q,
    double sample_rate,
    int mod_order,
    std::vector<float> *spectrum_mag = nullptr,
    std::vector<float> *spectrum_freqs = nullptr,
    size_t start = 0,
    size_t count = 0);

void apply_coarse_freq_sync(
    const std::vector<float> &in_i,
    const std::vector<float> &in_q,
    double freq_hz,
    double sample_rate,
    std::vector<float> &out_i,
    std::vector<float> &out_q);

struct CostasResult {
    std::vector<float> sym_i;
    std::vector<float> sym_q;
    std::vector<float> phase_rad;
    std::vector<float> error;
};

void apply_costas_loop(
    const std::vector<float> &in_i,
    const std::vector<float> &in_q,
    int mod_order,
    CostasResult &out,
    float loop_bw = 0.10f);

struct End2EndResult {
    bool found = false;
    bool crc_ok = false;
    int barker_pos = -1;
    int barker_corr = 0;
    int phase_rot_deg = 0;
    std::vector<uint8_t> rx_bits;
    std::vector<uint8_t> payload_bytes;
    std::string decoded_text;
};

void demodulate_symbols_to_bits(
    const std::vector<float> &sym_i,
    const std::vector<float> &sym_q,
    int mod_order,
    std::vector<uint8_t> &bits);

End2EndResult decode_end2end(
    const std::vector<float> &sym_i,
    const std::vector<float> &sym_q,
    int mod_order);
