#include "sdr_config.hpp"
#include "sdr_device.hpp"

#include <SoapySDR/Formats.hpp>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char *argv[])
{
    if (argc < 2) {
        std::cerr << "Использование: " << argv[0] << " <uri_устройства> [частота_Гц]\n";
        return EXIT_FAILURE;
    }

    SdrConfig cfg;
    const std::string uri = argv[1];
    const double freq_hz = (argc > 2) ? std::atof(argv[2]) : cfg.rx_freq;

    std::cout << "[RX] Инициализация устройства: " << uri << std::endl;

    SoapySDR::Device *dev = nullptr;
    SoapySDR::Stream *rx_stream = nullptr;

    try {
        dev = open_pluto_device(uri, true);
        if (!dev) {
            std::cerr << "[RX] Ошибка открытия устройства\n";
            return EXIT_FAILURE;
        }

        configure_channel(dev, SOAPY_SDR_RX, cfg.sample_rate, freq_hz, cfg.rx_gain);

        rx_stream = dev->setupStream(SOAPY_SDR_RX, SOAPY_SDR_CS16, {0});
        if (!rx_stream) {
            std::cerr << "[RX] Ошибка setupStream\n";
            SoapySDR::Device::unmake(dev);
            return EXIT_FAILURE;
        }

        size_t mtu = dev->getStreamMTU(rx_stream);
        std::vector<int16_t> rx_buf(2 * mtu);

        std::ofstream out(cfg.out_file, std::ios::binary);
        if (!out) {
            std::cerr << "[RX] Не удалось создать файл " << cfg.out_file << std::endl;
            dev->closeStream(rx_stream);
            SoapySDR::Device::unmake(dev);
            return EXIT_FAILURE;
        }

        dev->activateStream(rx_stream, 0, 0, 0);

        std::cout << "[RX] Частота: " << dev->getFrequency(SOAPY_SDR_RX, 0) / 1e6
                  << " МГц | Fs: " << cfg.sample_rate / 1e6
                  << " МГц | Усиление: " << cfg.rx_gain
                  << " дБ | MTU: " << mtu << std::endl;

        void *buffs[] = {rx_buf.data()};
        long long prev_time = 0;
        size_t ok_count = 0;
        size_t total_samples = 0;

        for (size_t i = 0; i < cfg.rx_packets; ++i) {
            int flags = 0;
            long long ts = 0;
            int got = dev->readStream(rx_stream, buffs, mtu, flags, ts, cfg.timeout_us);
            if (got < 0) {
                continue;
            }

            out.write(reinterpret_cast<const char *>(rx_buf.data()),
                      static_cast<std::streamsize>(sizeof(int16_t) * 2 * got));
            ++ok_count;
            total_samples += static_cast<size_t>(got);

            if (i % 20 == 0 || i == cfg.rx_packets - 1) {
                long long dt = (prev_time == 0) ? 0LL : (ts - prev_time);
                std::cout << "[RX] Буфер " << i << ": сэмплов=" << got
                          << ", flags=" << flags << ", dt=" << dt << " нс" << std::endl;
            }
            prev_time = ts;
        }

        std::cout << "[RX] Отчет: принято буферов " << ok_count << "/" << cfg.rx_packets
                  << ", всего сэмплов: " << total_samples
                  << ", сохранено в " << cfg.out_file << std::endl;

        out.close();
        safe_close_stream(dev, rx_stream);
        SoapySDR::Device::unmake(dev);

        return (ok_count > 0) ? EXIT_SUCCESS : EXIT_FAILURE;
    } catch (const std::exception &ex) {
        std::cerr << "[RX] Исключение: " << ex.what() << std::endl;
        safe_close_stream(dev, rx_stream);
        if (dev) {
            SoapySDR::Device::unmake(dev);
        }
        return EXIT_FAILURE;
    }
}
