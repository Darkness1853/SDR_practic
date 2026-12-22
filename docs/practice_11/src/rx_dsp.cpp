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

void compute_offset_energies(
    const std::vector<float> &mf_i,
    const std::vector<float> &mf_q,
    size_t sps,
    std::vector<float> &energies,
    size_t start,
    size_t count)
{
    energies.assign(sps, 0.0f);
    const size_t n = std::min(mf_i.size(), mf_q.size());
    if (n == 0 || sps == 0 || start >= n) {
        return;
    }

    const size_t end = (count == 0) ? n : std::min(n, start + count);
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
            const size_t mod_off = (start + off) % sps;
            energies[mod_off] = static_cast<float>(sum_sq / static_cast<double>(samples_used));
        }
    }
}

size_t find_best_symbol_offset(
    const std::vector<float> &mf_i,
    const std::vector<float> &mf_q,
    size_t sps,
    size_t start,
    size_t count)
{
    if (sps == 0) {
        return 0;
    }
    std::vector<float> energies;
    compute_offset_energies(mf_i, mf_q, sps, energies, start, count);

    size_t best_offset = 0;
    float best_energy = -1.0f;
    for (size_t off = 0; off < energies.size(); ++off) {
        if (energies[off] > best_energy) {
            best_energy = energies[off];
            best_offset = off;
        }
    }
    return best_offset;
}

void gardner_symbol_sync(
    const std::vector<float> &mf_i,
    const std::vector<float> &mf_q,
    size_t sps,
    TimingSyncResult &out,
    float bn_ts,
    float zeta,
    size_t start_offset)
{
    out.sym_i.clear();
    out.sym_q.clear();
    out.sym_idx.clear();
    out.ted_error.clear();
    out.timing_offset.clear();

    const size_t n = std::min(mf_i.size(), mf_q.size());
    if (n <= sps || sps < 2) {
        return;
    }

    double sum_sq = 0.0;
    for (size_t i = 0; i < n; ++i) {
        const double iv = static_cast<double>(mf_i[i]);
        const double qv = static_cast<double>(mf_q[i]);
        sum_sq += iv * iv + qv * qv;
    }
    const double rms = std::sqrt(sum_sq / static_cast<double>(n));
    const double norm = (rms > 1e-6) ? (1.0 / rms) : 1.0;

    const double d_sps = static_cast<double>(sps);
    const double d_zeta = static_cast<double>(zeta);
    const double theta = (static_cast<double>(bn_ts) / d_sps) / (d_zeta + 1.0 / (4.0 * d_zeta));
    const double denom = 1.0 + 2.0 * d_zeta * theta + theta * theta;
    const double kp = 1.0;
    const double k1 = (-4.0 * d_zeta * theta) / (denom * kp);
    const double k2 = (-4.0 * theta * theta) / (denom * kp);

    double p1 = 0.0;
    double p2 = static_cast<double>(start_offset % sps) / d_sps;
    const size_t half_sps = sps / 2;

    for (size_t base = 0; base + sps < n; base += sps) {
        size_t off = static_cast<size_t>(std::llround(p2 * d_sps)) % sps;
        size_t idx_prev = base + off;
        size_t idx_mid = idx_prev + half_sps;
        size_t idx_curr = idx_prev + sps;
        if (idx_curr >= n) {
            break;
        }

        const double i_prev = static_cast<double>(mf_i[idx_prev]) * norm;
        const double q_prev = static_cast<double>(mf_q[idx_prev]) * norm;
        const double i_mid = static_cast<double>(mf_i[idx_mid]) * norm;
        const double q_mid = static_cast<double>(mf_q[idx_mid]) * norm;
        const double i_curr = static_cast<double>(mf_i[idx_curr]) * norm;
        const double q_curr = static_cast<double>(mf_q[idx_curr]) * norm;

        const double e = (i_curr - i_prev) * i_mid + (q_curr - q_prev) * q_mid;
        p1 = e * k1;
        p2 = p2 + p1 + e * k2;
        while (p2 >= 1.0) {
            p2 -= 1.0;
        }
        while (p2 < 0.0) {
            p2 += 1.0;
        }

        out.sym_i.push_back(mf_i[idx_curr]);
        out.sym_q.push_back(mf_q[idx_curr]);
        out.sym_idx.push_back(static_cast<float>(idx_curr));
        out.ted_error.push_back(static_cast<float>(e));
        out.timing_offset.push_back(static_cast<float>(p2 * d_sps));
    }
}
