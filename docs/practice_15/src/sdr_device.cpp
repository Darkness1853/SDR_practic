#include "sdr_device.hpp"

#include <chrono>
#include <thread>

SoapySDR::Device *open_pluto_device(
    const std::string &uri,
    bool enable_direct,
    int attempts,
    const std::atomic<bool> *running)
{
    const bool try_direct = enable_direct && (uri.rfind("ip:", 0) != 0);
    for (int i = 0; i < attempts; ++i) {
        if (running && !running->load()) {
            return nullptr;
        }
        if (try_direct) {
            try {
                SoapySDR::Kwargs args;
                args["driver"] = "plutosdr";
                args["uri"] = uri;
                args["loopback"] = "0";
                args["direct"] = "1";
                args["timestamp_every"] = "1920";
                return SoapySDR::Device::make(args);
            } catch (...) {
                if (running && !running->load()) {
                    return nullptr;
                }
            }
        }
        try {
            SoapySDR::Kwargs args;
            args["driver"] = "plutosdr";
            args["uri"] = uri;
            args["loopback"] = "0";
            args["direct"] = "0";
            return SoapySDR::Device::make(args);
        } catch (...) {
            if (running && !running->load()) {
                return nullptr;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }
    return nullptr;
}

void configure_channel(SoapySDR::Device *dev, int direction, double sample_rate, double freq_hz, double gain_db)
{
    dev->setSampleRate(direction, 0, sample_rate);
    dev->setFrequency(direction, 0, freq_hz);
    if (direction == SOAPY_SDR_RX) {
        dev->setGainMode(direction, 0, false);
    }
    dev->setGain(direction, 0, gain_db);
}

void safe_close_stream(SoapySDR::Device *dev, SoapySDR::Stream *&stream)
{
    if (dev && stream) {
        dev->deactivateStream(stream, 0, 0);
        dev->closeStream(stream);
        stream = nullptr;
    }
}
