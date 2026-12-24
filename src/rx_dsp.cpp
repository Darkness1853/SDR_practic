#include "rx_dsp.hpp"

#include <algorithm>
#include <cmath>
#include <complex>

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

static float sample_at(const std::vector<float> &v, double pos, bool use_interp)
{
    if (v.empty()) {
        return 0.0f;
    }
    const double max_pos = static_cast<double>(v.size() - 1);
    const double clamped = std::clamp(pos, 0.0, max_pos);
    if (!use_interp) {
        return v[static_cast<size_t>(std::llround(clamped))];
    }
    const size_t i0 = static_cast<size_t>(std::floor(clamped));
    const size_t i1 = std::min(i0 + 1, v.size() - 1);
    const float frac = static_cast<float>(clamped - static_cast<double>(i0));
    return v[i0] * (1.0f - frac) + v[i1] * frac;
}

void gardner_symbol_sync(
    const std::vector<float> &mf_i,
    const std::vector<float> &mf_q,
    size_t sps,
    TimingSyncResult &out,
    float bn_ts,
    float zeta,
    size_t start_offset,
    bool use_interp)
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

    double peak_amp = 0.0;
    for (size_t i = 0; i < n; ++i) {
        const double mag = std::hypot(static_cast<double>(mf_i[i]), static_cast<double>(mf_q[i]));
        peak_amp = std::max(peak_amp, mag);
    }
    const double squelch = peak_amp * 0.22;

    double sum_sq = 0.0;
    size_t active_n = 0;
    for (size_t i = 0; i < n; ++i) {
        const double iv = static_cast<double>(mf_i[i]);
        const double qv = static_cast<double>(mf_q[i]);
        if (std::hypot(iv, qv) > squelch) {
            sum_sq += iv * iv + qv * qv;
            ++active_n;
        }
    }
    const double rms = (active_n > 0) ? std::sqrt(sum_sq / static_cast<double>(active_n)) : 1.0;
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
    double base = 0.0;
    const double half_sps = 0.5 * d_sps;
    const double d_n = static_cast<double>(n);

    while (base + p2 * d_sps + d_sps < d_n) {
        const double pos_prev = base + p2 * d_sps;
        const double pos_mid = pos_prev + half_sps;
        const double pos_curr = pos_prev + d_sps;

        const float raw_i_curr = sample_at(mf_i, pos_curr, use_interp);
        const float raw_q_curr = sample_at(mf_q, pos_curr, use_interp);

        const double i_prev = static_cast<double>(sample_at(mf_i, pos_prev, use_interp)) * norm;
        const double q_prev = static_cast<double>(sample_at(mf_q, pos_prev, use_interp)) * norm;
        const double i_mid = static_cast<double>(sample_at(mf_i, pos_mid, use_interp)) * norm;
        const double q_mid = static_cast<double>(sample_at(mf_q, pos_mid, use_interp)) * norm;
        const double i_curr = static_cast<double>(raw_i_curr) * norm;
        const double q_curr = static_cast<double>(raw_q_curr) * norm;

        double e = 0.0;
        if (std::hypot(static_cast<double>(raw_i_curr), static_cast<double>(raw_q_curr)) > squelch) {
            e = (i_curr - i_prev) * i_mid + (q_curr - q_prev) * q_mid;
            p1 = e * k1;
            p2 = p2 + p1 + e * k2;
            while (p2 >= 1.0) {
                p2 -= 1.0;
                base += d_sps;
            }
            while (p2 < 0.0) {
                p2 += 1.0;
                base -= d_sps;
            }
        }
        base += d_sps;

        out.sym_i.push_back(raw_i_curr);
        out.sym_q.push_back(raw_q_curr);
        out.sym_idx.push_back(static_cast<float>(pos_curr));
        out.ted_error.push_back(static_cast<float>(e));
        out.timing_offset.push_back(static_cast<float>(p2 * d_sps));
    }
}

static void fft_radix2(std::vector<std::complex<double>> &buf)
{
    const size_t n = buf.size();
    if (n <= 1) {
        return;
    }

    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(buf[i], buf[j]);
        }
    }

    const double two_pi = 2.0 * std::acos(-1.0);
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -two_pi / static_cast<double>(len);
        const std::complex<double> wlen(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (size_t j = 0; j < len / 2; ++j) {
                const std::complex<double> u = buf[i + j];
                const std::complex<double> v = buf[i + j + len / 2] * w;
                buf[i + j] = u + v;
                buf[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

double estimate_coarse_freq_offset(
    const std::vector<float> &in_i,
    const std::vector<float> &in_q,
    double sample_rate,
    int mod_order,
    std::vector<float> *spectrum_mag,
    std::vector<float> *spectrum_freqs,
    size_t start,
    size_t count)
{
    const size_t total = std::min(in_i.size(), in_q.size());
    if (total == 0 || sample_rate <= 0.0 || start >= total) {
        if (spectrum_mag) spectrum_mag->clear();
        if (spectrum_freqs) spectrum_freqs->clear();
        return 0.0;
    }

    const size_t avail = (count == 0) ? (total - start) : std::min(total - start, count);
    size_t n_fft = 1;
    while (n_fft * 2 <= avail && n_fft < 8192) {
        n_fft *= 2;
    }
    if (n_fft < 64) {
        n_fft = 64;
    }

    const int order = (mod_order >= 4) ? 4 : 2;
    std::vector<std::complex<double>> buf(n_fft, std::complex<double>(0.0, 0.0));
    const size_t copy_n = std::min(avail, n_fft);
    for (size_t k = 0; k < copy_n; ++k) {
        const std::complex<double> z(static_cast<double>(in_i[start + k]),
                                      static_cast<double>(in_q[start + k]));
        std::complex<double> zp = z * z;
        if (order == 4) {
            zp = zp * zp;
        }
        buf[k] = zp;
    }

    fft_radix2(buf);

    if (spectrum_mag) spectrum_mag->resize(n_fft);
    if (spectrum_freqs) spectrum_freqs->resize(n_fft);

    const size_t half = n_fft / 2;
    size_t best_shifted = 0;
    double best_mag = -1.0;

    for (size_t s = 0; s < n_fft; ++s) {
        const size_t raw_idx = (s + half) % n_fft;
        const double mag = std::abs(buf[raw_idx]);
        const double freq = (static_cast<double>(s) - static_cast<double>(half)) * (sample_rate / static_cast<double>(n_fft));
        if (spectrum_mag) (*spectrum_mag)[s] = static_cast<float>(mag);
        if (spectrum_freqs) (*spectrum_freqs)[s] = static_cast<float>(freq / static_cast<double>(order));
        if (mag > best_mag) {
            best_mag = mag;
            best_shifted = s;
        }
    }

    const double peak_freq = (static_cast<double>(best_shifted) - static_cast<double>(half)) *
                             (sample_rate / static_cast<double>(n_fft));
    return peak_freq / static_cast<double>(order);
}

void apply_coarse_freq_sync(
    const std::vector<float> &in_i,
    const std::vector<float> &in_q,
    double freq_hz,
    double sample_rate,
    std::vector<float> &out_i,
    std::vector<float> &out_q)
{
    const size_t n = std::min(in_i.size(), in_q.size());
    out_i.resize(n);
    out_q.resize(n);
    if (n == 0 || sample_rate <= 0.0) {
        return;
    }
    if (std::fabs(freq_hz) < 1e-6) {
        std::copy_n(in_i.begin(), n, out_i.begin());
        std::copy_n(in_q.begin(), n, out_q.begin());
        return;
    }

    const double two_pi = 2.0 * std::acos(-1.0);
    const double dphi = -two_pi * freq_hz / sample_rate;
    for (size_t k = 0; k < n; ++k) {
        const double ang = dphi * static_cast<double>(k);
        const double c = std::cos(ang);
        const double s = std::sin(ang);
        const double iv = static_cast<double>(in_i[k]);
        const double qv = static_cast<double>(in_q[k]);
        out_i[k] = static_cast<float>(iv * c - qv * s);
        out_q[k] = static_cast<float>(iv * s + qv * c);
    }
}

void apply_costas_loop(
    const std::vector<float> &in_i,
    const std::vector<float> &in_q,
    int mod_order,
    CostasResult &out,
    float loop_bw)
{
    const size_t n = std::min(in_i.size(), in_q.size());
    out.sym_i.resize(n);
    out.sym_q.resize(n);
    out.phase_rad.resize(n);
    out.error.resize(n);
    if (n == 0) {
        return;
    }

    double peak_amp = 0.0;
    for (size_t k = 0; k < n; ++k) {
        const double mag = std::hypot(static_cast<double>(in_i[k]), static_cast<double>(in_q[k]));
        peak_amp = std::max(peak_amp, mag);
    }
    const double squelch = peak_amp * 0.22;

    double sum_sq = 0.0;
    size_t active_n = 0;
    for (size_t k = 0; k < n; ++k) {
        const double iv = static_cast<double>(in_i[k]);
        const double qv = static_cast<double>(in_q[k]);
        if (std::hypot(iv, qv) > squelch) {
            sum_sq += iv * iv + qv * qv;
            ++active_n;
        }
    }
    const double rms = (active_n > 0) ? std::sqrt(sum_sq / static_cast<double>(active_n)) : 1.0;
    const double norm = (rms > 1e-6) ? (1.0 / rms) : 1.0;

    const double alpha = std::clamp(static_cast<double>(loop_bw), 0.005, 0.5);
    const double beta = 0.25 * alpha * alpha;
    const double two_pi = 2.0 * std::acos(-1.0);
    const bool is_qpsk = (mod_order >= 4);

    double phase = 0.0;
    double freq = 0.0;

    for (size_t k = 0; k < n; ++k) {
        const double iv = static_cast<double>(in_i[k]);
        const double qv = static_cast<double>(in_q[k]);
        const double c = std::cos(phase);
        const double s = std::sin(phase);

        const double oi = iv * c + qv * s;
        const double oq = -iv * s + qv * c;
        const double ni = oi * norm;
        const double nq = oq * norm;

        double err = 0.0;
        if (std::hypot(iv, qv) > squelch) {
            if (is_qpsk) {
                const double si = (ni >= 0.0) ? 1.0 : -1.0;
                const double sq = (nq >= 0.0) ? 1.0 : -1.0;
                err = si * nq - sq * ni;
            } else {
                err = ni * nq;
            }

            freq += beta * err;
            phase += freq + alpha * err;
            while (phase >= two_pi) {
                phase -= two_pi;
            }
            while (phase < 0.0) {
                phase += two_pi;
            }
        }

        out.sym_i[k] = static_cast<float>(oi);
        out.sym_q[k] = static_cast<float>(oq);
        out.phase_rad[k] = static_cast<float>(phase);
        out.error[k] = static_cast<float>(err);
    }
}

void demodulate_symbols_to_bits(
    const std::vector<float> &sym_i,
    const std::vector<float> &sym_q,
    int mod_order,
    std::vector<uint8_t> &bits)
{
    const size_t n = std::min(sym_i.size(), sym_q.size());
    const bool is_qpsk = (mod_order >= 4);
    bits.clear();
    bits.reserve(is_qpsk ? (2 * n) : n);

    for (size_t k = 0; k < n; ++k) {
        bits.push_back((sym_i[k] >= 0.0f) ? 1U : 0U);
        if (is_qpsk) {
            bits.push_back((sym_q[k] >= 0.0f) ? 1U : 0U);
        }
    }
}

static uint8_t read_byte_msb(const std::vector<uint8_t> &bits, size_t offset)
{
    uint8_t val = 0;
    for (int b = 0; b < 8; ++b) {
        val = static_cast<uint8_t>((val << 1) | (bits[offset + static_cast<size_t>(b)] & 1U));
    }
    return val;
}

End2EndResult decode_end2end(
    const std::vector<float> &sym_i,
    const std::vector<float> &sym_q,
    int mod_order)
{
    End2EndResult best{};
    const size_t n = std::min(sym_i.size(), sym_q.size());
    if (n < 24) {
        return best;
    }

    float peak_mag = 0.0f;
    for (size_t k = 0; k < n; ++k) {
        peak_mag = std::max(peak_mag, std::hypot(sym_i[k], sym_q[k]));
    }
    if (peak_mag < 120.0f) {
        return best;
    }
    const float active_thresh = peak_mag * 0.22f;

    static const uint8_t barker13[13] = {1, 1, 1, 1, 1, 0, 0, 1, 1, 0, 1, 0, 1};
    const int num_rots = (mod_order >= 4) ? 4 : 2;
    const int rot_step_deg = (mod_order >= 4) ? 90 : 180;
    const size_t bits_per_sym = (mod_order >= 4) ? 2 : 1;

    std::vector<float> rot_i(n);
    std::vector<float> rot_q(n);
    std::vector<uint8_t> bits;

    for (int r = 0; r < num_rots; ++r) {
        const int deg = r * rot_step_deg;
        for (size_t k = 0; k < n; ++k) {
            const float iv = sym_i[k];
            const float qv = sym_q[k];
            if (deg == 0) {
                rot_i[k] = iv;
                rot_q[k] = qv;
            } else if (deg == 90) {
                rot_i[k] = -qv;
                rot_q[k] = iv;
            } else if (deg == 180) {
                rot_i[k] = -iv;
                rot_q[k] = -qv;
            } else {
                rot_i[k] = qv;
                rot_q[k] = -iv;
            }
        }

        demodulate_symbols_to_bits(rot_i, rot_q, mod_order, bits);
        if (bits.size() < 37) {
            continue;
        }

        for (size_t i = 0; i + 13 <= bits.size(); ++i) {
            const size_t sym_idx = i / bits_per_sym;
            if (sym_idx < n && std::hypot(sym_i[sym_idx], sym_q[sym_idx]) < active_thresh) {
                continue;
            }
            int corr = 0;
            for (size_t k = 0; k < 13; ++k) {
                corr += (bits[i + k] == barker13[k]) ? 1 : -1;
            }
            if (corr >= 12) {
                End2EndResult cand{};
                cand.found = true;
                cand.barker_pos = static_cast<int>(i);
                cand.barker_corr = corr;
                cand.phase_rot_deg = deg;
                cand.rx_bits = bits;

                const size_t len_off = i + 13;
                if (len_off + 24 <= bits.size()) {
                    const uint8_t len = read_byte_msb(bits, len_off);
                    const size_t pay_off = len_off + 8;
                    const size_t crc_off = pay_off + static_cast<size_t>(len) * 8;
                    if (len >= 1 && len <= 128 && crc_off + 16 <= bits.size()) {
                        uint8_t calc_xor = len;
                        uint8_t calc_sum = len;
                        cand.payload_bytes.resize(len);
                        for (size_t bi = 0; bi < len; ++bi) {
                            const uint8_t bv = read_byte_msb(bits, pay_off + bi * 8);
                            cand.payload_bytes[bi] = bv;
                            calc_xor ^= bv;
                            calc_sum = static_cast<uint8_t>(calc_sum + bv + bi + 1);
                        }
                        const uint8_t rx_xor = read_byte_msb(bits, crc_off);
                        const uint8_t rx_sum = read_byte_msb(bits, crc_off + 8);
                        cand.crc_ok = (calc_xor == rx_xor) && (calc_sum == rx_sum);
                        for (uint8_t ch : cand.payload_bytes) {
                            cand.decoded_text.push_back((ch >= 32 && ch <= 126) ? static_cast<char>(ch) : '.');
                        }
                        if (cand.crc_ok) {
                            return cand;
                        }
                    }
                }
                if (!best.found || cand.barker_corr > best.barker_corr) {
                    best = std::move(cand);
                }
            }
        }
    }
    return best;
}
