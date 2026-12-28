#pragma once

#include "rx_dsp.hpp"
#include "sdr_config.hpp"

#include <atomic>
#include <cstddef>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct SignalStats {
    double i_min = 0.0;
    double i_max = 0.0;
    double q_min = 0.0;
    double q_max = 0.0;
    double i_rms = 0.0;
    double q_rms = 0.0;
};

class SdrGuiApp {
public:
    explicit SdrGuiApp(const std::string &source = "pluto1.pcm", double rx_freq_hz = 800e6);
    ~SdrGuiApp();

    void apply_theme();
    void render();
    bool load_file(const std::string &path);
    void configure_view(int week_preset, int offset_override, int length_override, bool force_bpsk = false);

private:
    void start_live_rx(const std::string &uri, double rx_freq_hz);
    void stop_live_rx();
    void rx_worker(std::string uri, double rx_freq_hz);
    void sync_live_snapshot();
    void update_stats();
    void update_rx_dsp();
    void render_sidebar();
    void render_plots();

    SdrConfig cfg_{};
    std::string source_;
    std::string status_msg_;

    std::atomic<bool> live_mode_{false};
    std::atomic<bool> rx_running_{false};
    std::atomic<bool> paused_{false};
    std::atomic<float> rx_gain_db_{50.0f};
    std::atomic<bool> rx_gain_dirty_{false};
    std::atomic<size_t> rx_buffers_{0};
    std::atomic<size_t> rx_total_samples_{0};
    std::thread rx_thread_;
    std::mutex data_mutex_;

    std::vector<float> ring_i_;
    std::vector<float> ring_q_;
    size_t ring_capacity_ = 100000;
    size_t ring_write_pos_ = 0;
    size_t ring_count_ = 0;

    std::vector<float> samples_i_;
    std::vector<float> samples_q_;
    std::vector<float> samples_mag_;
    std::vector<float> sample_idx_;
    std::vector<float> win_x_;
    std::vector<float> win_raw_i_;
    std::vector<float> win_raw_q_;
    std::vector<float> win_raw_mag_;
    std::vector<float> cfo_i_;
    std::vector<float> cfo_q_;
    std::vector<float> cfo_spec_mag_;
    std::vector<float> cfo_spec_freqs_;
    std::vector<float> mf_i_;
    std::vector<float> mf_q_;
    std::vector<float> mf_mag_;
    std::vector<float> sym_i_;
    std::vector<float> sym_q_;
    std::vector<float> sym_idx_;
    std::vector<float> offset_energies_;
    TimingSyncResult timing_sync_;
    CostasResult costas_;
    End2EndResult e2e_;
    SignalStats stats_{};
    size_t dsp_win_off_ = 0;
    size_t dsp_win_len_ = 0;

    char source_buf_[256] = {};
    char tx_text_buf_[128] = "SDR_Hello";
    std::string last_saved_text_;
    size_t last_saved_buf_ = 0;
    std::string e2e_saved_msg_;
    int tx_every_n_ = 6;
    float tx_gain_db_ = 89.0f;
    int view_offset_ = 0;
    int view_length_ = 25000;
    bool show_i_ = true;
    bool show_q_ = true;
    bool show_mag_ = false;
    bool use_mf_ = true;
    bool use_cfo_ = true;
    bool auto_cfo_ = true;
    bool show_cfo_spec_ = false;
    float cfo_hz_ = 0.0f;
    bool use_costas_ = true;
    bool show_costas_plot_ = false;
    float costas_bw_ = 0.10f;
    bool show_symbols_ = true;
    bool use_gardner_ = true;
    bool use_interp_ = true;
    bool show_ted_err_ = false;
    float gardner_bn_ts_ = 0.01f;
    bool auto_offset_ = false;
    bool show_offset_energy_ = true;
    bool eye_use_q_ = false;
    bool refit_axes_ = true;
    int symbol_offset_ = 0;
    bool tx_qpsk_ = true;
    bool tx_auto_ = true;
    bool tx_hold_prev_ = false;
    long long tx_once_id_ = 0;
    bool scroll_e2e_ = false;
    bool lang_en_ = false;
};
