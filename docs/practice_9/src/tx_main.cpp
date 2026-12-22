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
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--bpsk") {
            mode = ModulationMode::BPSK;
        } else if (arg == "--qpsk") {
            mode = ModulationMode::QPSK;
        } else {
            freq_tx = std::atof(arg.c_str());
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
        build_tx_burst(tx_buf, tx_mtu, cfg.tx_payload, cfg.pulse_i, cfg.sps, mode);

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

        for (size_t i = 0; g_running.load(); ++i) {
            if (i % 20 == 0) {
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
                        build_tx_burst(tx_buf, tx_mtu, cfg.tx_payload, cfg.pulse_i, cfg.sps, mode);
                        std::cout << "[TX] Переключена модуляция: "
                                  << (mode == ModulationMode::QPSK ? "QPSK" : "BPSK") << std::endl;
                    }
                }
            }

            int rx_flags = 0;
            long long time_ns = 0;
            int got = dev->readStream(rx_stream, rx_buffs, rx_mtu, rx_flags, time_ns, cfg.timeout_us);

            if (i % cfg.tx_every_n == 0) {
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
