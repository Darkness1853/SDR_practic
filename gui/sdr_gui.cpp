#include "sdr_gui.hpp"
#include "rx_dsp.hpp"
#include "sdr_device.hpp"

#include "imgui.h"
#include "implot.h"
#include <SoapySDR/Formats.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>

static bool ends_with_pcm(const std::string &s)
{
    const std::string ext = ".pcm";
    return s.size() >= ext.size() && s.compare(s.size() - ext.size(), ext.size(), ext) == 0;
}

SdrGuiApp::SdrGuiApp(const std::string &source, double rx_freq_hz)
    : source_(source)
{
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

            if (out) {
                out.write(reinterpret_cast<const char *>(rx_buf.data()),
                          static_cast<std::streamsize>(sizeof(int16_t) * 2 * got));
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

    const size_t count = samples_i_.size();
    samples_mag_.resize(count);
    sample_idx_.resize(count);
    for (size_t i = 0; i < count; ++i) {
        const float iv = samples_i_[i];
        const float qv = samples_q_[i];
        samples_mag_[i] = std::sqrt(iv * iv + qv * qv);
        sample_idx_[i] = static_cast<float>(i);
    }
    update_stats();
    update_rx_dsp();
}

bool SdrGuiApp::load_file(const std::string &path)
{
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

    const size_t count = static_cast<size_t>(bytes) / 4;
    std::vector<int16_t> raw(count * 2);
    if (!in.read(reinterpret_cast<char *>(raw.data()), bytes)) {
        status_msg_ = "Ошибка чтения файла";
        return false;
    }

    samples_i_.resize(count);
    samples_q_.resize(count);
    samples_mag_.resize(count);
    sample_idx_.resize(count);

    for (size_t i = 0; i < count; ++i) {
        const float iv = static_cast<float>(raw[2 * i]);
        const float qv = static_cast<float>(raw[2 * i + 1]);
        samples_i_[i] = iv;
        samples_q_[i] = qv;
        samples_mag_[i] = std::sqrt(iv * iv + qv * qv);
        sample_idx_[i] = static_cast<float>(i);
    }

    update_stats();
    update_rx_dsp();
    if (count > 0) {
        symbol_offset_ = static_cast<int>(find_best_symbol_offset(mf_i_, mf_q_, cfg_.sps));
        update_rx_dsp();

        float peak_mag = 0.0f;
        for (float m : samples_mag_) {
            peak_mag = std::max(peak_mag, m);
        }
        const float thresh = peak_mag * 0.35f;
        size_t first_burst = 0;
        for (size_t i = 0; i < count; ++i) {
            if (samples_mag_[i] > thresh) {
                first_burst = (i > 100) ? (i - 100) : 0;
                break;
            }
        }
        view_offset_ = static_cast<int>(first_burst);
        view_length_ = std::min(static_cast<int>(count - first_burst), 500);
        symbol_offset_ = static_cast<int>(find_best_symbol_offset(
            mf_i_, mf_q_, cfg_.sps, static_cast<size_t>(view_offset_), static_cast<size_t>(view_length_)));
        update_rx_dsp();
    }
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
    apply_matched_filter(samples_i_, samples_q_, cfg_.sps, mf_i_, mf_q_);
    const size_t n = mf_i_.size();
    mf_mag_.resize(n);
    for (size_t i = 0; i < n; ++i) {
        const float iv = mf_i_[i];
        const float qv = mf_q_[i];
        mf_mag_[i] = std::sqrt(iv * iv + qv * qv);
    }

    const auto &src_i = use_mf_ ? mf_i_ : samples_i_;
    const auto &src_q = use_mf_ ? mf_q_ : samples_q_;
    sample_symbols(src_i, src_q, cfg_.sps, static_cast<size_t>(symbol_offset_), sym_i_, sym_q_, sym_idx_);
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

    if (live_mode_.load()) {
        ImGui::Text("Буферов RX: %zu", rx_buffers_.load());
        ImGui::Text("Принято сэмплов: %zu", rx_total_samples_.load());
        float gain_ui = rx_gain_db_.load();
        if (ImGui::SliderFloat("Усиление RX (дБ)", &gain_ui, 0.0f, 73.0f, "%.1f")) {
            rx_gain_db_.store(gain_ui);
            rx_gain_dirty_.store(true);
        }
        if (ImGui::Button(tx_qpsk_ ? "Модуляция: QPSK" : "Модуляция: BPSK", ImVec2(-1.0f, 0.0f))) {
            tx_qpsk_ = !tx_qpsk_;
            std::ofstream mode_out("/tmp/sdr_tx_mode");
            if (mode_out) {
                mode_out << (tx_qpsk_ ? "qpsk" : "bpsk") << '\n';
            }
        }
        if (ImGui::Button(paused_.load() ? "Продолжить" : "Пауза", ImVec2(-1.0f, 0.0f))) {
            paused_.store(!paused_.load());
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.00f, 1.00f), "%s", tr("Окно отображения", "Display Window"));

    const int total = static_cast<int>(samples_i_.size());
    if (total > 0) {
        ImGui::SliderInt(tr("Смещение", "Offset"), &view_offset_, 0, std::max(0, total - 1));
        ImGui::SliderInt(tr("Длина", "Length"), &view_length_, 500, std::min(total, 100000));

        if (ImGui::Button("4k", ImVec2(64.0f, 0.0f))) view_length_ = std::min(total, 4000);
        ImGui::SameLine();
        if (ImGui::Button("25k", ImVec2(64.0f, 0.0f))) view_length_ = std::min(total, 25000);
        ImGui::SameLine();
        if (ImGui::Button("100k", ImVec2(-1.0f, 0.0f))) {
            view_offset_ = 0;
            view_length_ = std::min(total, 100000);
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
    ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.00f, 1.00f), "%s", tr("Приемник (СФ / Символы)", "Receiver (MF / Symbols)"));
    bool dsp_dirty = false;
    if (ImGui::Checkbox(tr("Согласованный фильтр", "Matched Filter"), &use_mf_)) {
        dsp_dirty = true;
    }
    ImGui::Checkbox(tr("Символьные отсчеты", "Symbol Samples"), &show_symbols_);
    const int max_off = (cfg_.sps > 1) ? static_cast<int>(cfg_.sps - 1) : 0;
    if (ImGui::SliderInt(tr("Сдвиг", "Offset"), &symbol_offset_, 0, max_off)) {
        dsp_dirty = true;
    }
    if (ImGui::Button(tr("Авто-сдвиг (по макс. энергии)", "Auto Offset (Max Energy)"), ImVec2(-1.0f, 0.0f))) {
        const size_t win_off = (view_offset_ > 0) ? static_cast<size_t>(view_offset_) : 0;
        const size_t win_len = (view_length_ > 0) ? static_cast<size_t>(view_length_) : 0;
        symbol_offset_ = static_cast<int>(find_best_symbol_offset(mf_i_, mf_q_, cfg_.sps, win_off, win_len));
        dsp_dirty = true;
    }
    if (dsp_dirty) {
        update_rx_dsp();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.00f, 1.00f), "%s", tr("Статистика", "Statistics"));
    ImGui::Text("%s: %zu (%.3f %s)", tr("В окне", "Samples"), samples_i_.size(),
                static_cast<double>(samples_i_.size()) / cfg_.sample_rate, tr("с", "s"));
    ImGui::Text("I: min %.0f | max %.0f | RMS %.1f", stats_.i_min, stats_.i_max, stats_.i_rms);
    ImGui::Text("Q: min %.0f | max %.0f | RMS %.1f", stats_.q_min, stats_.q_max, stats_.q_rms);

    ImGui::EndChild();
}

void SdrGuiApp::render_plots()
{
    auto tr = [&](const char *ru, const char *en) { return lang_en_ ? en : ru; };

    ImGui::BeginChild("PlotsArea", ImVec2(0.0f, 0.0f), false);

    const int total = static_cast<int>(samples_i_.size());
    const int offset = std::clamp(view_offset_, 0, std::max(0, total - 1));
    const int count = std::min(view_length_, std::max(0, total - offset));

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float wave_h = avail.y * 0.54f;

    const auto &plot_i = (use_mf_ && mf_i_.size() == samples_i_.size()) ? mf_i_ : samples_i_;
    const auto &plot_q = (use_mf_ && mf_q_.size() == samples_q_.size()) ? mf_q_ : samples_q_;
    const auto &plot_mag = (use_mf_ && mf_mag_.size() == samples_mag_.size()) ? mf_mag_ : samples_mag_;

    if (ImPlot::BeginPlot(tr("Временная область (I/Q)", "Time Domain (I/Q)"),
                          ImVec2(-1.0f, wave_h), ImPlotFlags_Crosshairs)) {
        ImPlot::SetupAxes(tr("Отсчет (n)", "Sample (n)"), tr("Амплитуда", "Amplitude"),
                          ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_None);
        ImPlot::SetupAxisLimits(ImAxis_Y1, -2200.0, 2200.0, ImGuiCond_Once);
        if (count > 0) {
            if (show_i_) {
                ImPlotSpec spec_i;
                spec_i.LineColor = ImVec4(0.25f, 0.75f, 1.00f, 1.00f);
                spec_i.LineWeight = 1.3f;
                ImPlot::PlotLine("Real (I)", &sample_idx_[offset], &plot_i[offset], count, spec_i);
            }
            if (show_q_) {
                ImPlotSpec spec_q;
                spec_q.LineColor = ImVec4(1.00f, 0.38f, 0.42f, 1.00f);
                spec_q.LineWeight = 1.3f;
                ImPlot::PlotLine("Imag (Q)", &sample_idx_[offset], &plot_q[offset], count, spec_q);
            }
            if (show_mag_) {
                ImPlotSpec spec_m;
                spec_m.LineColor = ImVec4(1.00f, 0.78f, 0.25f, 0.90f);
                spec_m.LineWeight = 1.2f;
                ImPlot::PlotLine("|z|", &sample_idx_[offset], &plot_mag[offset], count, spec_m);
            }
            if (show_symbols_ && !sym_idx_.empty() && cfg_.sps > 0) {
                const size_t s_start = static_cast<size_t>(offset) / cfg_.sps;
                const size_t s_end = std::min(sym_idx_.size(),
                    (static_cast<size_t>(offset + count) + cfg_.sps - 1) / cfg_.sps);
                if (s_end > s_start) {
                    const int s_count = static_cast<int>(s_end - s_start);
                    ImPlotSpec spec_sym;
                    spec_sym.Marker = ImPlotMarker_Circle;
                    spec_sym.MarkerSize = 4.0f;
                    spec_sym.MarkerFillColor = ImVec4(1.00f, 0.85f, 0.20f, 0.95f);
                    spec_sym.MarkerLineColor = ImVec4(1.00f, 0.85f, 0.20f, 0.95f);
                    ImPlot::PlotScatter(tr("Символы (I)", "Symbols (I)"),
                                        &sym_idx_[s_start], &sym_i_[s_start], s_count, spec_sym);
                }
            }
        }
        ImPlot::EndPlot();
    }

    const float rem_h = std::max(120.0f, ImGui::GetContentRegionAvail().y);
    const float const_size = std::min(avail.x * 0.45f, rem_h);

    if (ImPlot::BeginPlot(tr("Фазовое созвездие (I vs Q)", "Constellation (I vs Q)"),
                          ImVec2(const_size, const_size), ImPlotFlags_Equal)) {
        ImPlot::SetupAxes("Real (I)", "Imag (Q)", ImPlotAxisFlags_None, ImPlotAxisFlags_None);
        ImPlot::SetupAxisLimits(ImAxis_X1, -2200.0, 2200.0, ImGuiCond_Once);
        ImPlot::SetupAxisLimits(ImAxis_Y1, -2200.0, 2200.0, ImGuiCond_Once);
        if (count > 0) {
            ImPlotSpec spec_iq;
            spec_iq.Marker = ImPlotMarker_Circle;
            spec_iq.MarkerSize = show_symbols_ ? 3.0f : 2.0f;
            spec_iq.MarkerFillColor = ImVec4(0.35f, 0.85f, 0.65f, 0.70f);
            spec_iq.MarkerLineColor = ImVec4(0.35f, 0.85f, 0.65f, 0.70f);
            if (show_symbols_ && !sym_i_.empty() && cfg_.sps > 0) {
                const size_t s_start = static_cast<size_t>(offset) / cfg_.sps;
                const size_t s_end = std::min(sym_i_.size(),
                    (static_cast<size_t>(offset + count) + cfg_.sps - 1) / cfg_.sps);
                if (s_end > s_start) {
                    const int s_count = std::min(static_cast<int>(s_end - s_start), 20000);
                    ImPlot::PlotScatter("IQ", &sym_i_[s_start], &sym_q_[s_start], s_count, spec_iq);
                }
            } else {
                const int scatter_count = std::min(count, 20000);
                ImPlot::PlotScatter("IQ", &plot_i[offset], &plot_q[offset], scatter_count, spec_iq);
            }
        }
        ImPlot::EndPlot();
    }

    ImGui::SameLine();

    if (ImPlot::BeginPlot(tr("Глазковая диаграмма (I)", "Eye Diagram (I)"),
                          ImVec2(-1.0f, const_size))) {
        const int eye_len = static_cast<int>(cfg_.sps * 2);
        ImPlot::SetupAxes(tr("Отсчет в окне", "Sample in Eye"), tr("Амплитуда (I)", "Amplitude (I)"),
                          ImPlotAxisFlags_None, ImPlotAxisFlags_None);
        ImPlot::SetupAxisLimits(ImAxis_X1, 0.0, static_cast<double>(std::max(1, eye_len - 1)), ImGuiCond_Always);
        ImPlot::SetupAxisLimits(ImAxis_Y1, -2200.0, 2200.0, ImGuiCond_Once);
        if (count >= eye_len && eye_len > 0) {
            std::vector<float> eye_x(static_cast<size_t>(eye_len));
            for (int k = 0; k < eye_len; ++k) {
                eye_x[static_cast<size_t>(k)] = static_cast<float>(k);
            }
            const int step = static_cast<int>(cfg_.sps);
            const int max_traces = 120;
            int traces = 0;
            ImPlotSpec spec_eye;
            spec_eye.LineColor = ImVec4(0.25f, 0.75f, 1.00f, 0.35f);
            spec_eye.LineWeight = 1.1f;
            for (int s = offset; s + eye_len <= offset + count && traces < max_traces; s += step) {
                ImPlot::PlotLine("##eye", eye_x.data(), &plot_i[static_cast<size_t>(s)], eye_len, spec_eye);
                ++traces;
            }
            const double markers[2] = {
                static_cast<double>(symbol_offset_),
                static_cast<double>(symbol_offset_ + step)
            };
            ImPlotSpec spec_mark;
            spec_mark.LineColor = ImVec4(1.00f, 0.85f, 0.20f, 0.90f);
            spec_mark.LineWeight = 1.5f;
            ImPlot::PlotInfLines(tr("Сдвиг", "Offset"), markers, 2, spec_mark);
        }
        ImPlot::EndPlot();
    }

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
