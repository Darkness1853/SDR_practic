#include <SoapySDR/Device.hpp>
#include <SoapySDR/Formats.hpp>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

static const double SAMPLE_RATE      = 1e6;
static const double CARRIER_FREQ_TX  = 800e6;
static const double CARRIER_FREQ_RX  = 850e6;
static const double TX_GAIN          = 40.0;
static const double RX_GAIN          = 30.0;
static const int16_t PULSE_I         = 1500 << 4;
static const int16_t PULSE_Q         = 1500 << 4;
static const size_t PACKETS_COUNT    = 2000;
static const size_t TX_EVERY_N       = 4;
static const long long TX_DELAY_NS   = 20LL * 1000 * 1000;
static const double PULSE_CYCLES     = 4.0;
static const double PI               = 3.14159265358979323846;
static const long TIMEOUT_US         = 400000;

static void fill_pulse_iq(std::vector<int16_t> &buf, size_t mtu)
{
    for (size_t i = 0; i < mtu; ++i) {
        double phase = 2.0 * PI * PULSE_CYCLES * static_cast<double>(i) / static_cast<double>(mtu);
        buf[2 * i]     = static_cast<int16_t>(static_cast<double>(PULSE_I) * std::cos(phase));
        buf[2 * i + 1] = static_cast<int16_t>(static_cast<double>(PULSE_Q) * std::sin(phase));
    }

    for (size_t i = 0; i < 2; ++i) {
        buf[i] = static_cast<int16_t>(0xffff);
        buf[10 + i] = static_cast<int16_t>(0xffff);
    }
}

static void write_tx_timestamp(std::vector<int16_t> &buf, long long tx_time)
{
    for (size_t i = 0; i < 8; ++i) {
        uint8_t byte_val = static_cast<uint8_t>((tx_time >> (i * 8)) & 0xff);
        buf[2 + i] = static_cast<int16_t>(byte_val << 4);
    }
}

static SoapySDR::Device *open_tx_device(const std::string &uri)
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
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }
    return nullptr;
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        std::cerr << "Использование: " << argv[0] << " <uri_устройства> [частота_TX_Гц]\n";
        return EXIT_FAILURE;
    }

    const std::string uri = argv[1];
    const double freq_tx = (argc > 2) ? std::atof(argv[2]) : CARRIER_FREQ_TX;

    std::cout << "[TX] Инициализация устройства: " << uri << std::endl;

    SoapySDR::Device *dev = nullptr;
    SoapySDR::Stream *rx_stream = nullptr;
    SoapySDR::Stream *tx_stream = nullptr;

    try {
        dev = open_tx_device(uri);
        if (!dev) {
            std::cerr << "[TX] Ошибка открытия устройства\n";
            return EXIT_FAILURE;
        }

        dev->setSampleRate(SOAPY_SDR_RX, 0, SAMPLE_RATE);
        dev->setFrequency(SOAPY_SDR_RX, 0, CARRIER_FREQ_RX);
        dev->setGain(SOAPY_SDR_RX, 0, RX_GAIN);

        dev->setSampleRate(SOAPY_SDR_TX, 0, SAMPLE_RATE);
        dev->setFrequency(SOAPY_SDR_TX, 0, freq_tx);
        dev->setGain(SOAPY_SDR_TX, 0, TX_GAIN);

        rx_stream = dev->setupStream(SOAPY_SDR_RX, SOAPY_SDR_CS16, {0});
        tx_stream = dev->setupStream(SOAPY_SDR_TX, SOAPY_SDR_CS16, {0});
        if (!rx_stream || !tx_stream) {
            std::cerr << "[TX] Ошибка setupStream\n";
            if (rx_stream) dev->closeStream(rx_stream);
            if (tx_stream) dev->closeStream(tx_stream);
            SoapySDR::Device::unmake(dev);
            return EXIT_FAILURE;
        }

        size_t rx_mtu = dev->getStreamMTU(rx_stream);
        size_t tx_mtu = dev->getStreamMTU(tx_stream);

        std::vector<int16_t> rx_buf(2 * rx_mtu);
        std::vector<int16_t> tx_buf(2 * tx_mtu);
        fill_pulse_iq(tx_buf, tx_mtu);

        dev->activateStream(rx_stream, 0, 0, 0);
        dev->activateStream(tx_stream, 0, 0, 0);

        std::cout << "[TX] TX: " << dev->getFrequency(SOAPY_SDR_TX, 0) / 1e6
                  << " МГц | RX(clock): " << dev->getFrequency(SOAPY_SDR_RX, 0) / 1e6
                  << " МГц | Fs: " << SAMPLE_RATE / 1e6
                  << " МГц | MTU TX/RX: " << tx_mtu << "/" << rx_mtu << std::endl;

        void *rx_buffs[] = {rx_buf.data()};
        const void *tx_buffs[] = {tx_buf.data()};
        size_t sent_packets = 0;
        size_t err_count = 0;

        for (size_t i = 0; i < PACKETS_COUNT; ++i) {
            int rx_flags = 0;
            long long time_ns = 0;
            int got = dev->readStream(rx_stream, rx_buffs, rx_mtu, rx_flags, time_ns, TIMEOUT_US);
            if (got < 0) {
                continue;
            }

            if (i % TX_EVERY_N == 0) {
                long long tx_time = time_ns + TX_DELAY_NS;
                write_tx_timestamp(tx_buf, tx_time);

                int tx_flags = SOAPY_SDR_HAS_TIME | SOAPY_SDR_END_BURST;
                int sent = dev->writeStream(tx_stream, tx_buffs, tx_mtu, tx_flags, tx_time, TIMEOUT_US);
                if (sent == static_cast<int>(tx_mtu)) {
                    ++sent_packets;
                } else {
                    ++err_count;
                }
            }
        }

        std::cout << "[TX] Отчет: отправлено импульсов "
                  << sent_packets << " (ошибок: " << err_count << ")" << std::endl;

        dev->deactivateStream(rx_stream, 0, 0);
        dev->deactivateStream(tx_stream, 0, 0);
        dev->closeStream(rx_stream);
        dev->closeStream(tx_stream);
        SoapySDR::Device::unmake(dev);

        return (err_count == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
    } catch (const std::exception &ex) {
        std::cerr << "[TX] Исключение: " << ex.what() << std::endl;
        if (dev && rx_stream) {
            dev->deactivateStream(rx_stream, 0, 0);
            dev->closeStream(rx_stream);
        }
        if (dev && tx_stream) {
            dev->deactivateStream(tx_stream, 0, 0);
            dev->closeStream(tx_stream);
        }
        if (dev) {
            SoapySDR::Device::unmake(dev);
        }
        return EXIT_FAILURE;
    }
}
