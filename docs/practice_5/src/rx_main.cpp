#include <SoapySDR/Device.hpp>
#include <SoapySDR/Formats.hpp>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

static const double SAMPLE_RATE   = 1e6;
static const double CARRIER_FREQ  = 800e6;
static const double RX_GAIN       = 30.0;
static const size_t PACKETS_COUNT = 2500;
static const long TIMEOUT_US      = 400000;
static const char *OUT_FILE       = "pluto1.pcm";

static SoapySDR::Device *open_rx_device(const std::string &uri)
{
    for (int attempt = 0; attempt < 10; ++attempt) {
        try {
            SoapySDR::Kwargs args;
            args["driver"] = "plutosdr";
            args["uri"] = uri;
            args["direct"] = "1";
            args["timestamp_every"] = "1920";
            args["loopback"] = "0";
            return SoapySDR::Device::make(args);
        } catch (...) {
            if (attempt == 9) {
                SoapySDR::Kwargs args;
                args["driver"] = "plutosdr";
                args["uri"] = uri;
                args["loopback"] = "0";
                return SoapySDR::Device::make(args);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }
    return nullptr;
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        std::cerr << "Использование: " << argv[0] << " <uri_устройства> [частота_Гц]\n";
        return EXIT_FAILURE;
    }

    const std::string uri = argv[1];
    const double freq_hz = (argc > 2) ? std::atof(argv[2]) : CARRIER_FREQ;

    std::cout << "[RX] Инициализация устройства: " << uri << std::endl;

    SoapySDR::Device *dev = nullptr;
    SoapySDR::Stream *rx_stream = nullptr;

    try {
        dev = open_rx_device(uri);
        if (!dev) {
            std::cerr << "[RX] Ошибка открытия устройства\n";
            return EXIT_FAILURE;
        }

        dev->setSampleRate(SOAPY_SDR_RX, 0, SAMPLE_RATE);
        dev->setFrequency(SOAPY_SDR_RX, 0, freq_hz);
        dev->setGain(SOAPY_SDR_RX, 0, RX_GAIN);

        rx_stream = dev->setupStream(SOAPY_SDR_RX, SOAPY_SDR_CS16, {0});
        if (!rx_stream) {
            std::cerr << "[RX] Ошибка setupStream\n";
            SoapySDR::Device::unmake(dev);
            return EXIT_FAILURE;
        }

        size_t mtu = dev->getStreamMTU(rx_stream);
        std::vector<int16_t> rx_buf(2 * mtu);

        std::ofstream out(OUT_FILE, std::ios::binary);
        if (!out) {
            std::cerr << "[RX] Не удалось создать файл " << OUT_FILE << std::endl;
            dev->closeStream(rx_stream);
            SoapySDR::Device::unmake(dev);
            return EXIT_FAILURE;
        }

        dev->activateStream(rx_stream, 0, 0, 0);

        std::cout << "[RX] Частота: " << dev->getFrequency(SOAPY_SDR_RX, 0) / 1e6
                  << " МГц | Fs: " << SAMPLE_RATE / 1e6
                  << " МГц | Усиление: " << RX_GAIN
                  << " дБ | MTU: " << mtu << std::endl;

        void *buffs[] = {rx_buf.data()};
        long long prev_time = 0;
        size_t ok_count = 0;
        size_t total_samples = 0;

        for (size_t i = 0; i < PACKETS_COUNT; ++i) {
            int flags = 0;
            long long ts = 0;
            int got = dev->readStream(rx_stream, buffs, mtu, flags, ts, TIMEOUT_US);
            if (got < 0) {
                continue;
            }

            out.write(reinterpret_cast<const char *>(rx_buf.data()),
                      static_cast<std::streamsize>(sizeof(int16_t) * 2 * got));
            ++ok_count;
            total_samples += static_cast<size_t>(got);

            if (i % 20 == 0 || i == PACKETS_COUNT - 1) {
                long long dt = (prev_time == 0) ? 0LL : (ts - prev_time);
                std::cout << "[RX] Буфер " << i << ": сэмплов=" << got
                          << ", flags=" << flags << ", dt=" << dt << " нс" << std::endl;
            }
            prev_time = ts;
        }

        std::cout << "[RX] Отчет: принято буферов " << ok_count << "/" << PACKETS_COUNT
                  << ", всего сэмплов: " << total_samples
                  << ", сохранено в " << OUT_FILE << std::endl;

        out.close();
        dev->deactivateStream(rx_stream, 0, 0);
        dev->closeStream(rx_stream);
        SoapySDR::Device::unmake(dev);

        return (ok_count > 0) ? EXIT_SUCCESS : EXIT_FAILURE;
    } catch (const std::exception &ex) {
        std::cerr << "[RX] Исключение: " << ex.what() << std::endl;
        if (dev && rx_stream) {
            dev->deactivateStream(rx_stream, 0, 0);
            dev->closeStream(rx_stream);
        }
        if (dev) {
            SoapySDR::Device::unmake(dev);
        }
        return EXIT_FAILURE;
    }
}
