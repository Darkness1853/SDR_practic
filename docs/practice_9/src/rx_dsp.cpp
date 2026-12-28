#include "rx_dsp.hpp"

#include <algorithm>
#include <cmath>

void apply_matched_filter(
    const std::vector<float> &in_i,
    const std::vector<float> &in_q,
    size_t sps,
    std::vector<float> &out_i,
    std::vector<float> &out_q)
{
    const size_t n = std::min(in_i.size(), in_q.size());
    out_i.assign(n, 0.0f);
    out_q.assign(n, 0.0f);
    if (n == 0 || sps == 0) {
        return;
    }

    double acc_i = 0.0;
    double acc_q = 0.0;
    const float inv_sps = 1.0f / static_cast<float>(sps);

    for (size_t i = 0; i < n; ++i) {
        acc_i += static_cast<double>(in_i[i]);
        acc_q += static_cast<double>(in_q[i]);
        if (i >= sps) {
            acc_i -= static_cast<double>(in_i[i - sps]);
            acc_q -= static_cast<double>(in_q[i - sps]);
        }
        out_i[i] = static_cast<float>(acc_i) * inv_sps;
        out_q[i] = static_cast<float>(acc_q) * inv_sps;
    }
}

void sample_symbols(
    const std::vector<float> &in_i,
    const std::vector<float> &in_q,
    size_t sps,
    size_t offset,
    std::vector<float> &sym_i,
    std::vector<float> &sym_q,
    std::vector<float> &sym_idx)
{
    sym_i.clear();
    sym_q.clear();
    sym_idx.clear();

    const size_t n = std::min(in_i.size(), in_q.size());
    if (n == 0 || sps == 0) {
        return;
    }

    const size_t start = offset % sps;
    const size_t expected = (n > start) ? ((n - start + sps - 1) / sps) : 0;
    sym_i.reserve(expected);
    sym_q.reserve(expected);
    sym_idx.reserve(expected);

    for (size_t i = start; i < n; i += sps) {
        sym_i.push_back(in_i[i]);
        sym_q.push_back(in_q[i]);
        sym_idx.push_back(static_cast<float>(i));
    }
}

size_t find_best_symbol_offset(
    const std::vector<float> &mf_i,
    const std::vector<float> &mf_q,
    size_t sps,
    size_t start,
    size_t count)
{
    const size_t n = std::min(mf_i.size(), mf_q.size());
    if (n == 0 || sps == 0 || start >= n) {
        return 0;
    }

    const size_t end = (count == 0) ? n : std::min(n, start + count);
    size_t best_offset = 0;
    double best_energy = -1.0;

    for (size_t off = 0; off < sps; ++off) {
        double sum_sq = 0.0;
        size_t samples_used = 0;
        for (size_t i = start + off; i < end; i += sps) {
            const double iv = static_cast<double>(mf_i[i]);
            const double qv = static_cast<double>(mf_q[i]);
            sum_sq += iv * iv + qv * qv;
            ++samples_used;
        }
        if (samples_used > 0) {
            const double avg = sum_sq / static_cast<double>(samples_used);
            if (avg > best_energy) {
                best_energy = avg;
                best_offset = (start + off) % sps;
            }
        }
    }
    return best_offset;
}
