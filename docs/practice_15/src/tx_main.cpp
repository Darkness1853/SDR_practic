#include "sdr_config.hpp"
#include "sdr_device.hpp"
#include "tx_signal.hpp"

#include <SoapySDR/Formats.hpp>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

static std::atomic<bool> g_running{true};

static void handle_signal(int)
{
    g_running.store(false);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        std::cerr << "Использование: " << argv[0] << " <uri_устройства> [--bpsk|--qpsk] [частота_TX_Гц]\n";
        return EXIT_FAILURE;
    }

    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    SdrConfig cfg;
    const std::string uri = argv[1];
    double freq_tx = cfg.tx_freq;
    ModulationMode mode = cfg.modulation;
    std::string payload = cfg.tx_payload;
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--bpsk") {
            mode = ModulationMode::BPSK;
        } else if (arg == "--qpsk") {
            mode = ModulationMode::QPSK;
        } else if (arg == "--text" && i + 1 < argc) {
            payload = argv[++i];
        } else {
            freq_tx = std::atof(arg.c_str());
        }
    }
    {
        std::ofstream text_out("/tmp/sdr_tx_text", std::ios::binary);
        if (text_out) {
            text_out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        }
        std::ofstream ctrl_out("/tmp/sdr_tx_ctrl");
        if (ctrl_out) {
            ctrl_out << "auto\n";
        }
        std::ofstream per_out("/tmp/sdr_tx_period");
        if (per_out) {
            per_out << cfg.tx_every_n << '\n';
        }
        std::ofstream txg_out("/tmp/sdr_tx_gain");
        if (txg_out) {
            txg_out << cfg.tx_gain << '\n';
        }
    }
    {
        std::ofstream mode_out("/tmp/sdr_tx_mode");
        if (mode_out) {
            mode_out << (mode == ModulationMode::QPSK ? "qpsk" : "bpsk") << '\n';
        }
    }

    std::cout << "[TX] Инициализация устройства: " << uri << std::endl;

    SoapySDR::Device *dev = nullptr;
    SoapySDR::Stream *rx_stream = nullptr;
    SoapySDR::Stream *tx_stream = nullptr;

    try {
        dev = open_pluto_device(uri, true, 10, &g_running);
        if (!dev) {
            std::cerr << "[TX] Ошибка открытия устройства\n";
            return EXIT_FAILURE;
        }

        configure_channel(dev, SOAPY_SDR_RX, cfg.sample_rate, cfg.clock_rx_freq, cfg.rx_gain);
        configure_channel(dev, SOAPY_SDR_TX, cfg.sample_rate, freq_tx, cfg.tx_gain);

        rx_stream = dev->setupStream(SOAPY_SDR_RX, SOAPY_SDR_CS16, {0});
        tx_stream = dev->setupStream(SOAPY_SDR_TX, SOAPY_SDR_CS16, {0});
        if (!rx_stream || !tx_stream) {
            std::cerr << "[TX] Ошибка setupStream\n";
            safe_close_stream(dev, rx_stream);
            safe_close_stream(dev, tx_stream);
            SoapySDR::Device::unmake(dev);
            return EXIT_FAILURE;
        }

        size_t rx_mtu = dev->getStreamMTU(rx_stream);
        size_t tx_mtu = dev->getStreamMTU(tx_stream);

        std::vector<int16_t> rx_buf(2 * rx_mtu);
        std::vector<int16_t> tx_buf(2 * tx_mtu);
        build_tx_burst(tx_buf, tx_mtu, payload, cfg.pulse_i, cfg.sps, mode);

        dev->activateStream(rx_stream, 0, 0, 0);
        dev->activateStream(tx_stream, 0, 0, 0);

        std::cout << "[TX] Модуляция: " << (mode == ModulationMode::QPSK ? "QPSK" : "BPSK")
                  << " | TX: " << dev->getFrequency(SOAPY_SDR_TX, 0) / 1e6
                  << " МГц | RX(clock): " << dev->getFrequency(SOAPY_SDR_RX, 0) / 1e6
                  << " МГц | Fs: " << cfg.sample_rate / 1e6
                  << " МГц | MTU TX/RX: " << tx_mtu << "/" << rx_mtu << std::endl;

        void *rx_buffs[] = {rx_buf.data()};
        const void *tx_buffs[] = {tx_buf.data()};
        size_t sent_packets = 0;
        size_t err_count = 0;
        std::string tx_ctrl = "auto";
        long long last_once_id = -1;
        bool send_once_pending = false;
        size_t tx_every_n = cfg.tx_every_n;
        double cur_tx_gain = cfg.tx_gain;

        for (size_t i = 0; g_running.load(); ++i) {
            if (i % 5 == 0) {
                std::ifstream ctrl_in("/tmp/sdr_tx_ctrl");
                std::string cmd;
                if (ctrl_in >> cmd) {
                    if (cmd == "once") {
                        long long oid = 0;
                        if (ctrl_in >> oid && oid != last_once_id) {
                            last_once_id = oid;
                            send_once_pending = true;
                        }
                        tx_ctrl = "idle";
                    } else {
                        tx_ctrl = cmd;
                    }
                }
            }
            if (i % 20 == 0) {
                bool rebuild = false;
                std::ifstream mode_in("/tmp/sdr_tx_mode");
                std::string m;
                if (mode_in >> m) {
                    ModulationMode next_mode = mode;
                    if (m == "bpsk") {
                        next_mode = ModulationMode::BPSK;
                    } else if (m == "qpsk") {
                        next_mode = ModulationMode::QPSK;
                    }
                    if (next_mode != mode) {
                        mode = next_mode;
                        rebuild = true;
                        std::cout << "[TX] Переключена модуляция: "
                                  << (mode == ModulationMode::QPSK ? "QPSK" : "BPSK") << std::endl;
                    }
                }
                std::ifstream text_in("/tmp/sdr_tx_text", std::ios::binary);
                if (text_in) {
                    std::string next_payload((std::istreambuf_iterator<char>(text_in)),
                                             std::istreambuf_iterator<char>());
                    if (!next_payload.empty() && next_payload != payload) {
                        payload = next_payload;
                        rebuild = true;
                        std::cout << "[TX] Обновлен payload (" << payload.size() << " байт)" << std::endl;
                    }
                }
                if (rebuild) {
                    build_tx_burst(tx_buf, tx_mtu, payload, cfg.pulse_i, cfg.sps, mode);
                }
                std::ifstream per_in("/tmp/sdr_tx_period");
                size_t next_per = 0;
                if (per_in >> next_per && next_per >= 1 && next_per <= 500) {
                    tx_every_n = next_per;
                }
                std::ifstream txg_in("/tmp/sdr_tx_gain");
                double next_tx_gain = cur_tx_gain;
                if (txg_in >> next_tx_gain && next_tx_gain >= 0.0 && next_tx_gain <= 89.0 &&
                    std::fabs(next_tx_gain - cur_tx_gain) > 0.2) {
                    cur_tx_gain = next_tx_gain;
                    dev->setGain(SOAPY_SDR_TX, 0, cur_tx_gain);
                }
            }

            int rx_flags = 0;
            long long time_ns = 0;
            int got = dev->readStream(rx_stream, rx_buffs, rx_mtu, rx_flags, time_ns, cfg.timeout_us);

            const bool should_tx =
                send_once_pending ||
                (tx_ctrl == "hold") ||
                (tx_ctrl == "auto" && (i % tx_every_n == 0));

            if (should_tx) {
                send_once_pending = false;
                int tx_flags = 0;
                long long tx_time = 0;
                if (got > 0) {
                    tx_time = time_ns + cfg.tx_delay_ns;
                    write_tx_timestamp(tx_buf, tx_time);
                    tx_flags = SOAPY_SDR_HAS_TIME | SOAPY_SDR_END_BURST;
                } else {
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }

                int sent = dev->writeStream(tx_stream, tx_buffs, tx_mtu, tx_flags, tx_time, cfg.timeout_us);
                if (sent == static_cast<int>(tx_mtu)) {
                    ++sent_packets;
                } else {
                    ++err_count;
                }
            }
        }

        std::cout << "[TX] Отчет: отправлено импульсов "
                  << sent_packets << " (ошибок: " << err_count << ")" << std::endl;

        safe_close_stream(dev, rx_stream);
        safe_close_stream(dev, tx_stream);
        SoapySDR::Device::unmake(dev);

        return (err_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
    } catch (const std::exception &ex) {
        std::cerr << "[TX] Исключение: " << ex.what() << std::endl;
        safe_close_stream(dev, rx_stream);
        safe_close_stream(dev, tx_stream);
        if (dev) {
            SoapySDR::Device::unmake(dev);
        }
        return EXIT_FAILURE;
    }
}
