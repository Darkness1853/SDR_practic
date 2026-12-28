#include "sdr_gui.hpp"
#include "rx_dsp.hpp"
#include "sdr_device.hpp"

#include "imgui.h"
#include "implot.h"
#include <SoapySDR/Formats.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>

static bool ends_with_pcm(const std::string &s)
{
    const std::string ext = ".pcm";
    return s.size() >= ext.size() && s.compare(s.size() - ext.size(), ext.size(), ext) == 0;
}

SdrGuiApp::SdrGuiApp(const std::string &source, double rx_freq_hz)
    : source_(source)
{
    std::snprintf(source_buf_, sizeof(source_buf_), "%s", source_.c_str());
    if (ends_with_pcm(source_)) {
        load_file(source_);
    } else {
        start_live_rx(source_, rx_freq_hz);
    }
}

SdrGuiApp::~SdrGuiApp()
{
    stop_live_rx();
}

void SdrGuiApp::apply_theme()
{
    ImGui::StyleColorsDark();
    ImPlot::StyleColorsDark();

    ImGuiStyle &style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;
    style.ChildRounding = 8.0f;
    style.FrameRounding = 5.0f;
    style.GrabRounding = 5.0f;
    style.WindowPadding = ImVec2(12.0f, 12.0f);
    style.ItemSpacing = ImVec2(10.0f, 8.0f);

    ImVec4 *c = style.Colors;
    c[ImGuiCol_WindowBg]       = ImVec4(0.08f, 0.09f, 0.12f, 1.00f);
    c[ImGuiCol_ChildBg]        = ImVec4(0.11f, 0.13f, 0.17f, 1.00f);
    c[ImGuiCol_FrameBg]        = ImVec4(0.16f, 0.19f, 0.25f, 1.00f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.22f, 0.26f, 0.34f, 1.00f);
    c[ImGuiCol_Button]         = ImVec4(0.18f, 0.42f, 0.72f, 1.00f);
    c[ImGuiCol_ButtonHovered]  = ImVec4(0.24f, 0.52f, 0.86f, 1.00f);
    c[ImGuiCol_ButtonActive]   = ImVec4(0.14f, 0.35f, 0.62f, 1.00f);
    c[ImGuiCol_Header]         = ImVec4(0.18f, 0.42f, 0.72f, 0.65f);
    c[ImGuiCol_CheckMark]      = ImVec4(0.35f, 0.78f, 1.00f, 1.00f);
    c[ImGuiCol_SliderGrab]     = ImVec4(0.35f, 0.78f, 1.00f, 1.00f);
}

void SdrGuiApp::start_live_rx(const std::string &uri, double rx_freq_hz)
{
    stop_live_rx();
    ring_i_.assign(ring_capacity_, 0.0f);
    ring_q_.assign(ring_capacity_, 0.0f);
    ring_write_pos_ = 0;
    ring_count_ = 0;
    rx_buffers_.store(0);
    rx_total_samples_.store(0);
    rx_gain_db_.store(static_cast<float>(cfg_.rx_gain));
    rx_gain_dirty_.store(false);
    tx_auto_ = true;
    {
        std::ofstream ctrl_out("/tmp/sdr_tx_ctrl");
        if (ctrl_out) {
            ctrl_out << "auto\n";
        }
    }
    live_mode_.store(true);
    rx_running_.store(true);
    {
        std::lock_guard<std::mutex> lock(data_mutex_);
        status_msg_ = "Подключение RX: " + uri;
    }
    rx_thread_ = std::thread(&SdrGuiApp::rx_worker, this, uri, rx_freq_hz);
}

void SdrGuiApp::stop_live_rx()
{
    rx_running_.store(false);
    if (rx_thread_.joinable()) {
        rx_thread_.join();
    }
}

void SdrGuiApp::rx_worker(std::string uri, double rx_freq_hz)
{
    SoapySDR::Device *dev = nullptr;
    SoapySDR::Stream *rx_stream = nullptr;

    try {
        dev = open_pluto_device(uri, true, 10, &rx_running_);
        if (!dev) {
            std::lock_guard<std::mutex> lock(data_mutex_);
            status_msg_ = "Ошибка открытия RX: " + uri;
            rx_running_.store(false);
            return;
        }

        configure_channel(dev, SOAPY_SDR_RX, cfg_.sample_rate, rx_freq_hz,
                          static_cast<double>(rx_gain_db_.load()));
        rx_stream = dev->setupStream(SOAPY_SDR_RX, SOAPY_SDR_CS16, {0});
        if (!rx_stream) {
            std::lock_guard<std::mutex> lock(data_mutex_);
            status_msg_ = "Ошибка setupStream RX";
            SoapySDR::Device::unmake(dev);
            rx_running_.store(false);
            return;
        }

        size_t mtu = dev->getStreamMTU(rx_stream);
        std::vector<int16_t> rx_buf(2 * mtu);
        std::ofstream out(cfg_.out_file, std::ios::binary);
        dev->activateStream(rx_stream, 0, 0, 0);

        {
            std::lock_guard<std::mutex> lock(data_mutex_);
            status_msg_ = "Live RX: " + uri;
        }

        void *buffs[] = {rx_buf.data()};
        const size_t max_file_samples = 4000000; // ~16 MB CS16
        size_t file_samples_written = 0;
        while (rx_running_.load()) {
            if (rx_gain_dirty_.exchange(false)) {
                dev->setGain(SOAPY_SDR_RX, 0, static_cast<double>(rx_gain_db_.load()));
            }
            int flags = 0;
            long long ts = 0;
            int got = dev->readStream(rx_stream, buffs, mtu, flags, ts, cfg_.timeout_us);
            if (got <= 0) {
                continue;
            }

            if (out && file_samples_written < max_file_samples) {
                const size_t to_write = std::min(static_cast<size_t>(got), max_file_samples - file_samples_written);
                out.write(reinterpret_cast<const char *>(rx_buf.data()),
                          static_cast<std::streamsize>(sizeof(int16_t) * 2 * to_write));
                file_samples_written += to_write;
                if (file_samples_written >= max_file_samples) {
                    out.close();
                }
            }

            rx_buffers_.fetch_add(1);
            rx_total_samples_.fetch_add(static_cast<size_t>(got));

            if (!paused_.load()) {
                std::lock_guard<std::mutex> lock(data_mutex_);
                for (int i = 0; i < got; ++i) {
                    ring_i_[ring_write_pos_] = static_cast<float>(rx_buf[2 * i]);
                    ring_q_[ring_write_pos_] = static_cast<float>(rx_buf[2 * i + 1]);
                    ring_write_pos_ = (ring_write_pos_ + 1) % ring_capacity_;
                    if (ring_count_ < ring_capacity_) {
                        ++ring_count_;
                    }
                }
            }
        }

        if (out) {
            out.close();
        }
        safe_close_stream(dev, rx_stream);
        SoapySDR::Device::unmake(dev);
    } catch (const std::exception &ex) {
        std::lock_guard<std::mutex> lock(data_mutex_);
        status_msg_ = std::string("Ошибка RX: ") + ex.what();
        safe_close_stream(dev, rx_stream);
        if (dev) {
            SoapySDR::Device::unmake(dev);
        }
    }
    rx_running_.store(false);
}

void SdrGuiApp::sync_live_snapshot()
{
    if (!live_mode_.load() || paused_.load()) {
        return;
    }

    static size_t last_rx_buffers = 0;
    static auto last_sync = std::chrono::steady_clock::now();
    const size_t cur_buffers = rx_buffers_.load();
    const auto now = std::chrono::steady_clock::now();
    if (cur_buffers == last_rx_buffers ||
        std::chrono::duration_cast<std::chrono::milliseconds>(now - last_sync).count() < 50) {
        return;
    }
    last_rx_buffers = cur_buffers;
    last_sync = now;

    {
        std::lock_guard<std::mutex> lock(data_mutex_);
        if (ring_count_ == 0) {
            return;
        }
        samples_i_.resize(ring_count_);
        samples_q_.resize(ring_count_);
        const size_t start = (ring_count_ < ring_capacity_) ? 0 : ring_write_pos_;
        for (size_t i = 0; i < ring_count_; ++i) {
            const size_t idx = (start + i) % ring_capacity_;
            samples_i_[i] = ring_i_[idx];
            samples_q_[i] = ring_q_[idx];
        }
    }

    if (view_length_ > 4000 && cur_buffers <= 5) {
        view_length_ = 4000;
    }
    update_stats();
    update_rx_dsp();
}

bool SdrGuiApp::load_file(const std::string &path)
{
    stop_live_rx();
    live_mode_.store(false);
    source_ = path;

    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        status_msg_ = "Файл не найден: " + path;
        return false;
    }

    const std::streamsize bytes = in.tellg();
    if (bytes <= 0 || (bytes % 4) != 0) {
        status_msg_ = "Некорректный размер CS16 файла";
        return false;
    }
    in.seekg(0, std::ios::beg);

    const size_t total_count = static_cast<size_t>(bytes) / 4;
    const size_t max_load_samples = 4000000;
    const size_t count = std::min(total_count, max_load_samples);
    std::vector<int16_t> raw(count * 2);
    if (!in.read(reinterpret_cast<char *>(raw.data()), static_cast<std::streamsize>(count * 4))) {
        status_msg_ = "Ошибка чтения файла";
        return false;
    }

    samples_i_.resize(count);
    samples_q_.resize(count);
    samples_mag_.clear();
    sample_idx_.clear();

    for (size_t i = 0; i < count; ++i) {
        samples_i_[i] = static_cast<float>(raw[2 * i]);
        samples_q_[i] = static_cast<float>(raw[2 * i + 1]);
    }

    update_stats();
    if (count > 0) {
        float peak_mag = 0.0f;
        for (size_t i = 0; i < count; ++i) {
            const float m = std::hypot(samples_i_[i], samples_q_[i]);
            peak_mag = std::max(peak_mag, m);
        }
        const float thresh = peak_mag * 0.35f;
        size_t first_burst = 0;
        for (size_t i = 0; i < count; ++i) {
            if (std::hypot(samples_i_[i], samples_q_[i]) > thresh) {
                first_burst = (i > 100) ? (i - 100) : 0;
                break;
            }
        }
        view_offset_ = static_cast<int>(first_burst);
        view_length_ = std::min(static_cast<int>(count - first_burst), 500);
        cfo_hz_ = static_cast<float>(estimate_coarse_freq_offset(
            samples_i_, samples_q_, cfg_.sample_rate, tx_qpsk_ ? 4 : 2,
            &cfo_spec_mag_, &cfo_spec_freqs_,
            static_cast<size_t>(view_offset_), static_cast<size_t>(view_length_)));
        update_rx_dsp();
        symbol_offset_ = static_cast<int>(find_best_symbol_offset(mf_i_, mf_q_, cfg_.sps));
        update_rx_dsp();
    }
    refit_axes_ = true;
    status_msg_ = "Файл: " + path + " (" + std::to_string(count) + " сэмплов)";
    return true;
}

void SdrGuiApp::update_stats()
{
    const size_t count = samples_i_.size();
    if (count == 0) {
        stats_ = SignalStats{};
        return;
    }

    SignalStats st{};
    st.i_min = st.i_max = samples_i_[0];
    st.q_min = st.q_max = samples_q_[0];
    double sum_i2 = 0.0;
    double sum_q2 = 0.0;

    for (size_t i = 0; i < count; ++i) {
        const double iv = samples_i_[i];
        const double qv = samples_q_[i];
        st.i_min = std::min(st.i_min, iv);
        st.i_max = std::max(st.i_max, iv);
        st.q_min = std::min(st.q_min, qv);
        st.q_max = std::max(st.q_max, qv);
        sum_i2 += iv * iv;
        sum_q2 += qv * qv;
    }

    st.i_rms = std::sqrt(sum_i2 / static_cast<double>(count));
    st.q_rms = std::sqrt(sum_q2 / static_cast<double>(count));
    stats_ = st;
}

void SdrGuiApp::update_rx_dsp()
{
    const size_t total = std::min(samples_i_.size(), samples_q_.size());
    if (total == 0) {
        dsp_win_off_ = 0;
        dsp_win_len_ = 0;
        win_x_.clear();
        win_raw_i_.clear();
        win_raw_q_.clear();
        win_raw_mag_.clear();
        cfo_i_.clear();
        cfo_q_.clear();
        mf_i_.clear();
        mf_q_.clear();
        mf_mag_.clear();
        sym_i_.clear();
        sym_q_.clear();
        sym_idx_.clear();
        offset_energies_.clear();
        timing_sync_ = TimingSyncResult{};
        return;
    }

    const size_t win_off = std::min(static_cast<size_t>(std::max(0, view_offset_)), total - 1);
    const size_t max_len = total - win_off;
    const size_t win_len = std::min(static_cast<size_t>(std::max(1, view_length_)), max_len);
    dsp_win_off_ = win_off;
    dsp_win_len_ = win_len;

    win_x_.resize(win_len);
    win_raw_i_.resize(win_len);
    win_raw_q_.resize(win_len);
    win_raw_mag_.resize(win_len);
    for (size_t k = 0; k < win_len; ++k) {
        const float iv = samples_i_[win_off + k];
        const float qv = samples_q_[win_off + k];
        win_x_[k] = static_cast<float>(win_off + k);
        win_raw_i_[k] = iv;
        win_raw_q_[k] = qv;
        win_raw_mag_[k] = std::sqrt(iv * iv + qv * qv);
    }

    const double est_cfo = estimate_coarse_freq_offset(
        win_raw_i_, win_raw_q_, cfg_.sample_rate, tx_qpsk_ ? 4 : 2,
        &cfo_spec_mag_, &cfo_spec_freqs_);
    if (auto_cfo_) {
        cfo_hz_ = static_cast<float>(est_cfo);
    }

    const std::vector<float> *base_i = &win_raw_i_;
    const std::vector<float> *base_q = &win_raw_q_;
    if (use_cfo_) {
        apply_coarse_freq_sync(win_raw_i_, win_raw_q_, static_cast<double>(cfo_hz_),
                               cfg_.sample_rate, cfo_i_, cfo_q_);
        base_i = &cfo_i_;
        base_q = &cfo_q_;
    }

    apply_matched_filter(*base_i, *base_q, cfg_.sps, mf_i_, mf_q_);
    mf_mag_.resize(win_len);
    for (size_t i = 0; i < win_len; ++i) {
        const float iv = mf_i_[i];
        const float qv = mf_q_[i];
        mf_mag_[i] = std::sqrt(iv * iv + qv * qv);
    }

    compute_offset_energies(mf_i_, mf_q_, cfg_.sps, offset_energies_);
    if (auto_offset_ && !offset_energies_.empty()) {
        size_t best_off = 0;
        for (size_t off = 1; off < offset_energies_.size(); ++off) {
            if (offset_energies_[off] > offset_energies_[best_off]) {
                best_off = off;
            }
        }
        symbol_offset_ = static_cast<int>(best_off);
    }

    const auto &src_i = use_mf_ ? mf_i_ : *base_i;
    const auto &src_q = use_mf_ ? mf_q_ : *base_q;
    if (use_gardner_) {
        gardner_symbol_sync(src_i, src_q, cfg_.sps, timing_sync_, gardner_bn_ts_, 0.707f,
                            static_cast<size_t>(symbol_offset_), use_interp_);
        sym_i_ = timing_sync_.sym_i;
        sym_q_ = timing_sync_.sym_q;
        sym_idx_ = timing_sync_.sym_idx;
    } else {
        sample_symbols(src_i, src_q, cfg_.sps, static_cast<size_t>(symbol_offset_), sym_i_, sym_q_, sym_idx_);
    }
    for (float &x : sym_idx_) {
        x += static_cast<float>(win_off);
    }
    if (use_costas_) {
        apply_costas_loop(sym_i_, sym_q_, tx_qpsk_ ? 4 : 2, costas_, costas_bw_);
        sym_i_ = costas_.sym_i;
        sym_q_ = costas_.sym_q;
    } else {
        costas_ = CostasResult{};
    }
    e2e_ = decode_end2end(sym_i_, sym_q_, tx_qpsk_ ? 4 : 2);
    if (e2e_.found && e2e_.crc_ok && !e2e_.decoded_text.empty()) {
        const size_t cur_buf = rx_buffers_.load();
        const bool should_save = live_mode_.load()
            ? (cur_buf != last_saved_buf_)
            : (e2e_.decoded_text != last_saved_text_);
        if (should_save) {
            std::ofstream out("rx_decoded.txt", std::ios::app);
            if (out) {
                out << e2e_.decoded_text << std::endl;
                last_saved_text_ = e2e_.decoded_text;
                last_saved_buf_ = cur_buf;
                e2e_saved_msg_ = lang_en_ ? "Auto-saved: rx_decoded.txt" : "Автосохранено: rx_decoded.txt";
            }
        }
    }
}

void SdrGuiApp::render_sidebar()
{
    auto tr = [&](const char *ru, const char *en) { return lang_en_ ? en : ru; };

    ImGui::BeginChild("Sidebar", ImVec2(310.0f, 0.0f), true);

    ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.00f, 1.00f), "PlutoSDR Signal Analyzer");
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 32.0f);
    if (ImGui::SmallButton(lang_en_ ? "EN" : "RU")) {
        lang_en_ = !lang_en_;
    }
    ImGui::Separator();

    {
        std::lock_guard<std::mutex> lock(data_mutex_);
        ImGui::TextWrapped("%s", status_msg_.c_str());
    }

    ImGui::SetNextItemWidth(195.0f);
    ImGui::InputText("##source", source_buf_, sizeof(source_buf_));
    ImGui::SameLine();
    if (ImGui::Button(tr("Открыть", "Open"), ImVec2(-1.0f, 0.0f))) {
        const std::string next_src(source_buf_);
        if (!next_src.empty()) {
            if (ends_with_pcm(next_src)) {
                load_file(next_src);
            } else {
                start_live_rx(next_src, cfg_.rx_freq);
            }
        }
    }

    if (live_mode_.load()) {
        ImGui::Text("%s: %zu", tr("Буферов RX", "RX Buffers"), rx_buffers_.load());
        ImGui::Text("%s: %zu", tr("Принято сэмплов", "RX Samples"), rx_total_samples_.load());
        float gain_ui = rx_gain_db_.load();
        if (ImGui::SliderFloat(tr("Усиление RX (дБ)", "RX Gain (dB)"), &gain_ui, 0.0f, 73.0f, "%.1f")) {
            rx_gain_db_.store(gain_ui);
            rx_gain_dirty_.store(true);
        }
        if (ImGui::SliderFloat(tr("Усиление TX (дБ)", "TX Gain (dB)"), &tx_gain_db_, 0.0f, 89.0f, "%.1f")) {
            std::ofstream txg_out("/tmp/sdr_tx_gain");
            if (txg_out) {
                txg_out << tx_gain_db_ << '\n';
            }
        }
        if (ImGui::Button(tx_qpsk_ ? tr("Модуляция: QPSK", "Modulation: QPSK")
                                   : tr("Модуляция: BPSK", "Modulation: BPSK"),
                          ImVec2(-1.0f, 0.0f))) {
            tx_qpsk_ = !tx_qpsk_;
            std::ofstream mode_out("/tmp/sdr_tx_mode");
            if (mode_out) {
                mode_out << (tx_qpsk_ ? "qpsk" : "bpsk") << '\n';
            }
        }
        if (ImGui::Button(paused_.load() ? tr("Продолжить", "Resume") : tr("Пауза", "Pause"),
                          ImVec2(-1.0f, 0.0f))) {
            paused_.store(!paused_.load());
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.00f, 1.00f), "%s", tr("Окно отображения", "Display Window"));

    const int total = static_cast<int>(samples_i_.size());
    bool dsp_dirty = false;
    if (total > 0) {
        if (ImGui::SliderInt(tr("Смещение", "Offset"), &view_offset_, 0, std::max(0, total - 1))) {
            dsp_dirty = true;
        }
        if (ImGui::SliderInt(tr("Длина", "Length"), &view_length_, 200, std::min(total, 100000))) {
            dsp_dirty = true;
        }

        if (ImGui::Button("500", ImVec2(58.0f, 0.0f))) { view_length_ = std::min(total, 500); dsp_dirty = true; }
        ImGui::SameLine();
        if (ImGui::Button("4k", ImVec2(58.0f, 0.0f))) { view_length_ = std::min(total, 4000); dsp_dirty = true; }
        ImGui::SameLine();
        if (ImGui::Button("25k", ImVec2(58.0f, 0.0f))) { view_length_ = std::min(total, 25000); dsp_dirty = true; }
        ImGui::SameLine();
        if (ImGui::Button(tr("Авто", "Fit"), ImVec2(-1.0f, 0.0f))) {
            refit_axes_ = true;
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.00f, 1.00f), "%s", tr("Каналы", "Channels"));
    ImGui::Checkbox("Real (I)", &show_i_);
    ImGui::Checkbox("Imag (Q)", &show_q_);
    ImGui::Checkbox(tr("Огибающая |z|", "Envelope |z|"), &show_mag_);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.00f, 1.00f), "%s", tr("Частота (CFO)", "Frequency (CFO)"));
    if (ImGui::Checkbox(tr("Грубая част. синхр.", "Coarse Freq Sync"), &use_cfo_)) {
        dsp_dirty = true;
    }
    if (ImGui::Checkbox(tr("Авто-оценка CFO", "Auto CFO"), &auto_cfo_)) {
        dsp_dirty = true;
    }
    if (ImGui::SliderFloat(tr("CFO (Гц)", "CFO (Hz)"), &cfo_hz_, -50000.0f, 50000.0f, "%.1f")) {
        auto_cfo_ = false;
        dsp_dirty = true;
    }
    if (ImGui::Button(tr("Оценить CFO (FFT)", "Estimate CFO (FFT)"), ImVec2(-1.0f, 0.0f))) {
        const size_t win_off = (view_offset_ > 0) ? static_cast<size_t>(view_offset_) : 0;
        const size_t win_len = (view_length_ > 0) ? static_cast<size_t>(view_length_) : 0;
        cfo_hz_ = static_cast<float>(estimate_coarse_freq_offset(
            samples_i_, samples_q_, cfg_.sample_rate, tx_qpsk_ ? 4 : 2,
            &cfo_spec_mag_, &cfo_spec_freqs_, win_off, win_len));
        dsp_dirty = true;
    }
    ImGui::Checkbox(tr("Спектр CFO (z^M)", "CFO Spectrum (z^M)"), &show_cfo_spec_);
    if (ImGui::Checkbox(tr("Петля Костаса", "Costas Loop"), &use_costas_)) {
        dsp_dirty = true;
    }
    if (use_costas_) {
        if (ImGui::SliderFloat(tr("Полоса", "Costas BW"), &costas_bw_, 0.01f, 0.30f, "%.2f")) {
            dsp_dirty = true;
        }
        ImGui::Checkbox(tr("Фаза Костаса", "Costas Phase"), &show_costas_plot_);
    }
    if (!live_mode_.load()) {
        if (ImGui::Button(tx_qpsk_ ? tr("Режим Костаса: QPSK", "Costas Mode: QPSK")
                                   : tr("Режим Костаса: BPSK", "Costas Mode: BPSK"),
                          ImVec2(-1.0f, 0.0f))) {
            tx_qpsk_ = !tx_qpsk_;
            dsp_dirty = true;
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.00f, 1.00f), "%s", tr("Приемник (СФ / Символы)", "Receiver (MF / Symbols)"));
    if (ImGui::Checkbox(tr("Согласованный фильтр", "Matched Filter"), &use_mf_)) {
        dsp_dirty = true;
    }
    ImGui::Checkbox(tr("Символьные отсчеты", "Symbol Samples"), &show_symbols_);
    if (ImGui::Checkbox(tr("Синхр. Гарднера (TED)", "Gardner Timing Sync"), &use_gardner_)) {
        dsp_dirty = true;
    }
    if (use_gardner_) {
        if (ImGui::SliderFloat("Bn * Ts", &gardner_bn_ts_, 0.002f, 0.050f, "%.3f")) {
            dsp_dirty = true;
        }
        if (ImGui::Checkbox(tr("Лин. интерполяция", "Linear Interp"), &use_interp_)) {
            dsp_dirty = true;
        }
        if (ImGui::Button(show_ted_err_ ? tr("График TED: Ошибка e(n)", "TED Plot: Error e(n)")
                                        : tr("График TED: Сдвиг (p2)", "TED Plot: Offset (p2)"),
                          ImVec2(-1.0f, 0.0f))) {
            show_ted_err_ = !show_ted_err_;
        }
    } else {
        if (ImGui::Checkbox(tr("Авто-трекинг сдвига", "Auto-track Offset"), &auto_offset_)) {
            dsp_dirty = true;
        }
        const int max_off = (cfg_.sps > 1) ? static_cast<int>(cfg_.sps - 1) : 0;
        if (ImGui::SliderInt(tr("Сдвиг", "Offset"), &symbol_offset_, 0, max_off)) {
            auto_offset_ = false;
            dsp_dirty = true;
        }
        if (ImGui::Button(tr("Авто-сдвиг (по макс. энергии)", "Auto Offset (Max Energy)"), ImVec2(-1.0f, 0.0f))) {
            const size_t win_off = (view_offset_ > 0) ? static_cast<size_t>(view_offset_) : 0;
            const size_t win_len = (view_length_ > 0) ? static_cast<size_t>(view_length_) : 0;
            symbol_offset_ = static_cast<int>(find_best_symbol_offset(mf_i_, mf_q_, cfg_.sps, win_off, win_len));
            dsp_dirty = true;
        }
    }
    if (ImGui::Button(eye_use_q_ ? tr("Глазковая: канал Q", "Eye Channel: Q")
                                 : tr("Глазковая: канал I", "Eye Channel: I"),
                      ImVec2(-1.0f, 0.0f))) {
        eye_use_q_ = !eye_use_q_;
    }
    if (dsp_dirty) {
        update_rx_dsp();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.00f, 1.00f), "%s", tr("End2end (Прием данных)", "End2end (RX Data)"));
    if (live_mode_.load()) {
        ImGui::SetNextItemWidth(175.0f);
        ImGui::InputText("##txtext", tx_text_buf_, sizeof(tx_text_buf_));
        ImGui::SameLine();
        if (ImGui::Button(tr("Отправить", "Send"), ImVec2(-1.0f, 0.0f))) {
            std::ofstream txt_out("/tmp/sdr_tx_text", std::ios::binary);
            if (txt_out) {
                txt_out << tx_text_buf_;
            }
        }
        if (ImGui::Checkbox(tr("Авто-повтор TX", "Continuous TX"), &tx_auto_)) {
            std::ofstream ctrl_out("/tmp/sdr_tx_ctrl");
            if (ctrl_out) {
                ctrl_out << (tx_auto_ ? "auto\n" : "idle\n");
            }
        }
        if (tx_auto_) {
            if (ImGui::SliderInt(tr("Период TX (буф.)", "TX Period (buf)"), &tx_every_n_, 1, 100)) {
                std::ofstream per_out("/tmp/sdr_tx_period");
                if (per_out) {
                    per_out << tx_every_n_ << '\n';
                }
            }
        }
        if (ImGui::Button(tr("Отправить 1 раз", "Send Once"), ImVec2(142.0f, 0.0f))) {
            tx_auto_ = false;
            ++tx_once_id_;
            std::ofstream txt_out("/tmp/sdr_tx_text", std::ios::binary);
            if (txt_out) {
                txt_out << tx_text_buf_;
            }
            std::ofstream ctrl_out("/tmp/sdr_tx_ctrl");
            if (ctrl_out) {
                ctrl_out << "once " << tx_once_id_ << '\n';
            }
        }
        ImGui::SameLine();
        ImGui::Button(tr("Слать (удерж.)", "Hold to Send"), ImVec2(-1.0f, 0.0f));
        const bool held = ImGui::IsItemActive();
        if (held != tx_hold_prev_) {
            tx_hold_prev_ = held;
            tx_auto_ = false;
            if (held) {
                std::ofstream txt_out("/tmp/sdr_tx_text", std::ios::binary);
                if (txt_out) {
                    txt_out << tx_text_buf_;
                }
            }
            std::ofstream ctrl_out("/tmp/sdr_tx_ctrl");
            if (ctrl_out) {
                ctrl_out << (held ? "hold\n" : "idle\n");
            }
        }
    }
    if (e2e_.found) {
        ImGui::Text("Barker-13: OK (%d/13, %d deg)", e2e_.barker_corr, e2e_.phase_rot_deg);
        ImGui::Text("CRC: %s | %s: %zu", e2e_.crc_ok ? "OK" : "ERR",
                    tr("Байт", "Bytes"), e2e_.payload_bytes.size());
        if (!e2e_.decoded_text.empty()) {
            ImGui::TextWrapped("%s: \"%s\"", tr("Текст", "Text"), e2e_.decoded_text.c_str());
        }
        if (!e2e_saved_msg_.empty()) {
            ImGui::TextWrapped("%s", e2e_saved_msg_.c_str());
        }
    } else {
        ImGui::Text("%s", tr("Barker-13: не найден", "Barker-13: not found"));
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.00f, 1.00f), "%s", tr("Статистика", "Statistics"));
    ImGui::Text("%s: %zu (%.3f %s)",
                live_mode_.load() ? tr("В буфере", "Buffered") : tr("В файле", "Samples"),
                samples_i_.size(),
                static_cast<double>(samples_i_.size()) / cfg_.sample_rate, tr("с", "s"));
    ImGui::Text("I: min %.0f | max %.0f | RMS %.1f", stats_.i_min, stats_.i_max, stats_.i_rms);
    ImGui::Text("Q: min %.0f | max %.0f | RMS %.1f", stats_.q_min, stats_.q_max, stats_.q_rms);
    if (scroll_e2e_) {
        ImGui::SetScrollHereY(1.0f);
        scroll_e2e_ = false;
    }

    ImGui::EndChild();
}

void SdrGuiApp::render_plots()
{
    auto tr = [&](const char *ru, const char *en) { return lang_en_ ? en : ru; };

    ImGui::BeginChild("PlotsArea", ImVec2(0.0f, 0.0f), false);

    const int total = static_cast<int>(samples_i_.size());
    const int offset = std::clamp(view_offset_, 0, std::max(0, total - 1));
    const int count = std::min(static_cast<int>(dsp_win_len_),
                               std::min(view_length_, std::max(0, total - offset)));

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float wave_h = avail.y * 0.50f;

    const auto &raw_i = (use_cfo_ && cfo_i_.size() == dsp_win_len_) ? cfo_i_ : win_raw_i_;
    const auto &raw_q = (use_cfo_ && cfo_q_.size() == dsp_win_len_) ? cfo_q_ : win_raw_q_;
    const auto &plot_i = (use_mf_ && mf_i_.size() == dsp_win_len_) ? mf_i_ : raw_i;
    const auto &plot_q = (use_mf_ && mf_q_.size() == dsp_win_len_) ? mf_q_ : raw_q;
    const auto &plot_mag = (use_mf_ && mf_mag_.size() == dsp_win_len_) ? mf_mag_ : win_raw_mag_;

    double y_lim = 2200.0;
    if (count > 0 && (!live_mode_.load() || refit_axes_)) {
        float max_abs = 100.0f;
        for (int i = 0; i < count; ++i) {
            max_abs = std::max(max_abs, std::fabs(plot_i[static_cast<size_t>(i)]));
            max_abs = std::max(max_abs, std::fabs(plot_q[static_cast<size_t>(i)]));
        }
        y_lim = static_cast<double>(max_abs) * 1.15;
    }
    const ImGuiCond fit_cond = refit_axes_ ? ImGuiCond_Always : ImGuiCond_Once;

    if (ImPlot::BeginPlot(tr("Временная область (I/Q)", "Time Domain (I/Q)"),
                          ImVec2(-1.0f, wave_h), ImPlotFlags_Crosshairs)) {
        ImPlot::SetupAxes(tr("Отсчет (n)", "Sample (n)"), tr("Амплитуда", "Amplitude"),
                          ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_None);
        ImPlot::SetupAxisLimits(ImAxis_Y1, -y_lim, y_lim, fit_cond);
        if (count > 0 && win_x_.size() >= static_cast<size_t>(count)) {
            if (show_i_) {
                ImPlotSpec spec_i;
                spec_i.LineColor = ImVec4(0.25f, 0.75f, 1.00f, 1.00f);
                spec_i.LineWeight = 1.3f;
                ImPlot::PlotLine("Real (I)", win_x_.data(), plot_i.data(), count, spec_i);
            }
            if (show_q_) {
                ImPlotSpec spec_q;
                spec_q.LineColor = ImVec4(1.00f, 0.38f, 0.42f, 1.00f);
                spec_q.LineWeight = 1.3f;
                ImPlot::PlotLine("Imag (Q)", win_x_.data(), plot_q.data(), count, spec_q);
            }
            if (show_mag_) {
                ImPlotSpec spec_m;
                spec_m.LineColor = ImVec4(1.00f, 0.78f, 0.25f, 0.90f);
                spec_m.LineWeight = 1.2f;
                ImPlot::PlotLine("|z|", win_x_.data(), plot_mag.data(), count, spec_m);
            }
            if (show_symbols_ && !sym_idx_.empty()) {
                auto it_start = std::lower_bound(sym_idx_.begin(), sym_idx_.end(), static_cast<float>(offset));
                auto it_end = std::upper_bound(it_start, sym_idx_.end(), static_cast<float>(offset + count - 1));
                const size_t s_start = static_cast<size_t>(it_start - sym_idx_.begin());
                const size_t s_end = static_cast<size_t>(it_end - sym_idx_.begin());
                if (s_end > s_start) {
                    const int s_count = static_cast<int>(s_end - s_start);
                    if (show_i_) {
                        ImPlotSpec spec_sym_i;
                        spec_sym_i.Marker = ImPlotMarker_Circle;
                        spec_sym_i.MarkerSize = 4.0f;
                        spec_sym_i.MarkerFillColor = ImVec4(1.00f, 0.85f, 0.20f, 0.95f);
                        spec_sym_i.MarkerLineColor = ImVec4(1.00f, 0.85f, 0.20f, 0.95f);
                        ImPlot::PlotScatter(tr("Символы (I)", "Symbols (I)"),
                                            &sym_idx_[s_start], &sym_i_[s_start], s_count, spec_sym_i);
                    }
                    if (show_q_) {
                        ImPlotSpec spec_sym_q;
                        spec_sym_q.Marker = ImPlotMarker_Diamond;
                        spec_sym_q.MarkerSize = 4.0f;
                        spec_sym_q.MarkerFillColor = ImVec4(0.95f, 0.55f, 0.95f, 0.90f);
                        spec_sym_q.MarkerLineColor = ImVec4(0.95f, 0.55f, 0.95f, 0.90f);
                        ImPlot::PlotScatter(tr("Символы (Q)", "Symbols (Q)"),
                                            &sym_idx_[s_start], &sym_q_[s_start], s_count, spec_sym_q);
                    }
                }
            }
        }
        ImPlot::EndPlot();
    }

    const float rem_h = std::max(140.0f, ImGui::GetContentRegionAvail().y);
    const float const_size = std::min(avail.x * 0.34f, rem_h);

    if (ImPlot::BeginPlot(tr("Фазовое созвездие (I vs Q)", "Constellation (I vs Q)"),
                          ImVec2(const_size, const_size), ImPlotFlags_Equal)) {
        ImPlot::SetupAxes("Real (I)", "Imag (Q)", ImPlotAxisFlags_None, ImPlotAxisFlags_None);
        ImPlot::SetupAxisLimits(ImAxis_X1, -y_lim, y_lim, fit_cond);
        ImPlot::SetupAxisLimits(ImAxis_Y1, -y_lim, y_lim, fit_cond);
        if (count > 0) {
            ImPlotSpec spec_iq;
            spec_iq.Marker = ImPlotMarker_Circle;
            spec_iq.MarkerSize = show_symbols_ ? 3.2f : 2.0f;
            spec_iq.MarkerFillColor = ImVec4(0.35f, 0.85f, 0.65f, 0.75f);
            spec_iq.MarkerLineColor = ImVec4(0.35f, 0.85f, 0.65f, 0.75f);
            if (show_symbols_ && !sym_i_.empty() && !sym_idx_.empty()) {
                auto it_start = std::lower_bound(sym_idx_.begin(), sym_idx_.end(), static_cast<float>(offset));
                auto it_end = std::upper_bound(it_start, sym_idx_.end(), static_cast<float>(offset + count - 1));
                const size_t s_start = static_cast<size_t>(it_start - sym_idx_.begin());
                const size_t s_end = static_cast<size_t>(it_end - sym_idx_.begin());
                if (s_end > s_start) {
                    float sym_peak = 0.0f;
                    for (size_t k = s_start; k < s_end; ++k) {
                        sym_peak = std::max(sym_peak, std::hypot(sym_i_[k], sym_q_[k]));
                    }
                    const float sym_thresh = sym_peak * 0.22f;
                    std::vector<float> act_i;
                    std::vector<float> act_q;
                    act_i.reserve(s_end - s_start);
                    act_q.reserve(s_end - s_start);
                    for (size_t k = s_start; k < s_end; ++k) {
                        if (std::hypot(sym_i_[k], sym_q_[k]) > sym_thresh) {
                            act_i.push_back(sym_i_[k]);
                            act_q.push_back(sym_q_[k]);
                            if (act_i.size() >= 20000) {
                                break;
                            }
                        }
                    }
                    if (!act_i.empty()) {
                        ImPlot::PlotScatter("IQ", act_i.data(), act_q.data(),
                                            static_cast<int>(act_i.size()), spec_iq);
                    }
                }
            } else {
                const int scatter_count = std::min(count, 20000);
                ImPlot::PlotScatter("IQ", plot_i.data(), plot_q.data(), scatter_count, spec_iq);
            }
        }
        ImPlot::EndPlot();
    }

    ImGui::SameLine();

    const bool has_side_plot = show_cfo_spec_ || (show_costas_plot_ && use_costas_) || use_gardner_ || show_offset_energy_;
    const float right_w = std::max(200.0f, ImGui::GetContentRegionAvail().x);
    const float eye_w = has_side_plot ? right_w * 0.60f : -1.0f;
    const char *eye_title = eye_use_q_
        ? tr("Глазковая диаграмма (Q)", "Eye Diagram (Q)")
        : tr("Глазковая диаграмма (I)", "Eye Diagram (I)");

    if (ImPlot::BeginPlot(eye_title, ImVec2(eye_w, const_size))) {
        const int eye_len = static_cast<int>(cfg_.sps * 2);
        ImPlot::SetupAxes(tr("Отсчет в окне", "Sample in Eye"),
                          eye_use_q_ ? "Q" : "I",
                          ImPlotAxisFlags_None, ImPlotAxisFlags_None);
        ImPlot::SetupAxisLimits(ImAxis_X1, 0.0, static_cast<double>(std::max(1, eye_len - 1)), ImGuiCond_Always);
        ImPlot::SetupAxisLimits(ImAxis_Y1, -y_lim, y_lim, fit_cond);
        if (count >= eye_len && eye_len > 0) {
            std::vector<float> eye_x(static_cast<size_t>(eye_len));
            std::vector<float> eye_y(static_cast<size_t>(eye_len));
            for (int k = 0; k < eye_len; ++k) {
                eye_x[static_cast<size_t>(k)] = static_cast<float>(k);
            }
            float peak_iq = 0.0f;
            for (int k = 0; k < count; ++k) {
                peak_iq = std::max(peak_iq, std::hypot(plot_i[static_cast<size_t>(k)],
                                                       plot_q[static_cast<size_t>(k)]));
            }
            const float active_thresh = peak_iq * 0.22f;
            const int step = static_cast<int>(cfg_.sps);
            const int max_traces = 120;
            int traces = 0;
            ImPlotSpec spec_eye;
            spec_eye.LineColor = eye_use_q_
                ? ImVec4(1.00f, 0.45f, 0.50f, 0.42f)
                : ImVec4(0.25f, 0.75f, 1.00f, 0.42f);
            spec_eye.LineWeight = 1.15f;
            const bool apply_phase = use_costas_ && !costas_.phase_rad.empty();
            for (int s = 0; s + eye_len <= count && traces < max_traces; s += step) {
                float seg_peak = 0.0f;
                const size_t sym_pos = static_cast<size_t>(s / step);
                const float phi = apply_phase
                    ? costas_.phase_rad[std::min(sym_pos, costas_.phase_rad.size() - 1)]
                    : 0.0f;
                const float c = std::cos(phi);
                const float sn = std::sin(phi);
                for (int k = 0; k < eye_len; ++k) {
                    const float iv = plot_i[static_cast<size_t>(s + k)];
                    const float qv = plot_q[static_cast<size_t>(s + k)];
                    const float val = apply_phase
                        ? (eye_use_q_ ? (-iv * sn + qv * c) : (iv * c + qv * sn))
                        : (eye_use_q_ ? qv : iv);
                    eye_y[static_cast<size_t>(k)] = val;
                    seg_peak = std::max(seg_peak, std::fabs(val));
                }
                if (seg_peak > active_thresh) {
                    ImPlot::PlotLine("##eye", eye_x.data(), eye_y.data(), eye_len, spec_eye);
                    ++traces;
                }
            }
            const double eye_off = (use_gardner_ && !timing_sync_.timing_offset.empty())
                ? static_cast<double>(timing_sync_.timing_offset.back())
                : static_cast<double>(symbol_offset_);
            const double markers[2] = {
                eye_off,
                eye_off + static_cast<double>(step)
            };
            ImPlotSpec spec_mark;
            spec_mark.LineColor = ImVec4(1.00f, 0.85f, 0.20f, 0.90f);
            spec_mark.LineWeight = 1.5f;
            ImPlot::PlotInfLines(tr("Сдвиг", "Offset"), markers, 2, spec_mark);
        }
        ImPlot::EndPlot();
    }

    if (has_side_plot) {
    ImGui::SameLine();

    if (show_cfo_spec_) {
        if (ImPlot::BeginPlot(tr("Спектр CFO (z^M)", "CFO Spectrum (z^M)"), ImVec2(-1.0f, const_size))) {
            ImPlot::SetupAxes(tr("Частота (Гц)", "Freq (Hz)"), tr("Магнитуда", "Magnitude"),
                              ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
            if (!cfo_spec_mag_.empty() && cfo_spec_mag_.size() == cfo_spec_freqs_.size()) {
                ImPlotSpec spec_fft;
                spec_fft.LineColor = ImVec4(0.30f, 0.82f, 0.98f, 0.95f);
                spec_fft.LineWeight = 1.3f;
                ImPlot::PlotLine("|FFT(z^M)|", cfo_spec_freqs_.data(), cfo_spec_mag_.data(),
                                 static_cast<int>(cfo_spec_mag_.size()), spec_fft);

                const double est_x = static_cast<double>(cfo_hz_);
                ImPlotSpec spec_est;
                spec_est.LineColor = ImVec4(1.00f, 0.85f, 0.20f, 0.95f);
                spec_est.LineWeight = 1.8f;
                ImPlot::PlotInfLines("CFO", &est_x, 1, spec_est);
            }
            ImPlot::EndPlot();
        }
    } else if (show_costas_plot_ && use_costas_) {
        if (ImPlot::BeginPlot(tr("Петля Костаса (фаза, рад)", "Costas Loop (Phase, rad)"),
                              ImVec2(-1.0f, const_size))) {
            ImPlot::SetupAxes(tr("Символ", "Symbol"), tr("Фаза (рад)", "Phase (rad)"),
                              ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_None);
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0, 6.4, ImGuiCond_Always);
            if (!costas_.phase_rad.empty()) {
                const int s_count = static_cast<int>(costas_.phase_rad.size());
                std::vector<float> sx(static_cast<size_t>(s_count));
                for (int k = 0; k < s_count; ++k) {
                    sx[static_cast<size_t>(k)] = static_cast<float>(k);
                }
                ImPlotSpec spec_ph;
                spec_ph.LineColor = ImVec4(0.35f, 0.88f, 0.65f, 0.95f);
                spec_ph.LineWeight = 1.5f;
                ImPlot::PlotLine(tr("Фаза", "Phase"), sx.data(), costas_.phase_rad.data(), s_count, spec_ph);
            }
            ImPlot::EndPlot();
        }
    } else if (use_gardner_) {
        const char *ted_title = show_ted_err_
            ? tr("Ошибка TED e(n)", "TED Error e(n)")
            : tr("Гарднер (p2 * sps)", "Gardner (p2 * sps)");
        if (ImPlot::BeginPlot(ted_title, ImVec2(-1.0f, const_size))) {
            if (show_ted_err_) {
                ImPlot::SetupAxes(tr("Символ", "Symbol"), "e(n)",
                                  ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
            } else {
                ImPlot::SetupAxes(tr("Символ", "Symbol"), tr("Сдвиг (отсчет)", "Offset (sample)"),
                                  ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_None);
                ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0, static_cast<double>(cfg_.sps), ImGuiCond_Always);
            }
            if (!timing_sync_.timing_offset.empty() && !sym_idx_.empty()) {
                auto it_start = std::lower_bound(sym_idx_.begin(), sym_idx_.end(), static_cast<float>(offset));
                auto it_end = std::upper_bound(it_start, sym_idx_.end(), static_cast<float>(offset + count - 1));
                const size_t s_start = static_cast<size_t>(it_start - sym_idx_.begin());
                const size_t s_end = static_cast<size_t>(it_end - sym_idx_.begin());
                if (s_end > s_start) {
                    const int s_count = static_cast<int>(s_end - s_start);
                    std::vector<float> sx(static_cast<size_t>(s_count));
                    for (int k = 0; k < s_count; ++k) {
                        sx[static_cast<size_t>(k)] = static_cast<float>(s_start + static_cast<size_t>(k));
                    }
                    if (show_ted_err_) {
                        ImPlotSpec spec_err;
                        spec_err.LineColor = ImVec4(0.95f, 0.48f, 0.38f, 0.95f);
                        spec_err.LineWeight = 1.4f;
                        ImPlot::PlotLine("e(n)", sx.data(), &timing_sync_.ted_error[s_start], s_count, spec_err);
                    } else {
                        ImPlotSpec spec_off;
                        spec_off.LineColor = ImVec4(1.00f, 0.85f, 0.20f, 0.95f);
                        spec_off.LineWeight = 1.6f;
                        ImPlot::PlotLine(tr("Сдвиг (TED)", "Offset (TED)"),
                                         sx.data(), &timing_sync_.timing_offset[s_start], s_count, spec_off);
                    }
                }
            }
            ImPlot::EndPlot();
        }
    } else if (show_offset_energy_) {
        if (ImPlot::BeginPlot(tr("Энергия по сдвигу", "Offset Energy"), ImVec2(-1.0f, const_size))) {
            ImPlot::SetupAxes(tr("Сдвиг", "Offset"), tr("Энергия", "Energy"),
                              ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
            if (!offset_energies_.empty()) {
                const int n_off = static_cast<int>(offset_energies_.size());
                std::vector<double> xs(static_cast<size_t>(n_off));
                std::vector<double> ys(static_cast<size_t>(n_off));
                for (int k = 0; k < n_off; ++k) {
                    xs[static_cast<size_t>(k)] = static_cast<double>(k);
                    ys[static_cast<size_t>(k)] = static_cast<double>(offset_energies_[static_cast<size_t>(k)]);
                }
                ImPlotSpec spec_bar;
                spec_bar.FillColor = ImVec4(0.30f, 0.72f, 0.95f, 0.80f);
                ImPlot::PlotBars(tr("Энергия", "Energy"), xs.data(), ys.data(), n_off, 0.65, spec_bar);

                const double cur_x = static_cast<double>(symbol_offset_);
                ImPlotSpec spec_sel;
                spec_sel.LineColor = ImVec4(1.00f, 0.85f, 0.20f, 0.95f);
                spec_sel.LineWeight = 2.0f;
                ImPlot::PlotInfLines(tr("Выбран", "Selected"), &cur_x, 1, spec_sel);
            }
            ImPlot::EndPlot();
        }
    }
    }
    refit_axes_ = false;

    ImGui::EndChild();
}

void SdrGuiApp::render()
{
    sync_live_snapshot();

    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::Begin("MainWindow", nullptr, flags);
    render_sidebar();
    ImGui::SameLine();
    render_plots();
    ImGui::End();
}

void SdrGuiApp::configure_view(int week_preset, int offset_override, int length_override, bool force_bpsk)
{
    if (force_bpsk) {
        tx_qpsk_ = false;
    }
    if (offset_override >= 0) {
        view_offset_ = offset_override;
    }
    if (length_override > 0) {
        view_length_ = length_override;
    }
    if (week_preset == 9 || week_preset == 10) {
        use_mf_ = true;
        show_symbols_ = true;
        use_gardner_ = false;
        auto_offset_ = (week_preset == 10);
        show_offset_energy_ = (week_preset == 10);
        use_cfo_ = false;
        auto_cfo_ = false;
        use_costas_ = false;
        show_cfo_spec_ = false;
        show_costas_plot_ = false;
    } else if (week_preset == 11 || week_preset == 12) {
        show_offset_energy_ = true;
        use_mf_ = true;
        show_symbols_ = true;
        use_gardner_ = true;
        use_interp_ = (week_preset == 12);
        show_ted_err_ = (week_preset == 12);
        use_cfo_ = false;
        auto_cfo_ = false;
        use_costas_ = false;
        show_cfo_spec_ = false;
        show_costas_plot_ = false;
    } else if (week_preset == 13) {
        use_mf_ = true;
        show_symbols_ = true;
        use_gardner_ = true;
        use_interp_ = true;
        use_cfo_ = true;
        auto_cfo_ = true;
        show_cfo_spec_ = true;
        use_costas_ = false;
        show_costas_plot_ = false;
    } else if (week_preset == 14) {
        use_mf_ = true;
        show_symbols_ = true;
        use_gardner_ = true;
        use_interp_ = true;
        use_cfo_ = true;
        auto_cfo_ = true;
        show_cfo_spec_ = false;
        use_costas_ = true;
        show_costas_plot_ = true;
    } else if (week_preset == 15) {
        use_mf_ = true;
        show_symbols_ = true;
        use_gardner_ = true;
        use_interp_ = true;
        use_cfo_ = true;
        auto_cfo_ = true;
        show_cfo_spec_ = false;
        use_costas_ = true;
        show_costas_plot_ = false;
        show_ted_err_ = false;
        scroll_e2e_ = true;
    }
    refit_axes_ = true;
    update_rx_dsp();
}
