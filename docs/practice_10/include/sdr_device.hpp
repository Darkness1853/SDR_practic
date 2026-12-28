#pragma once

#include <SoapySDR/Device.hpp>
#include <atomic>
#include <string>

SoapySDR::Device *open_pluto_device(
    const std::string &uri,
    bool enable_direct,
    int attempts = 10,
    const std::atomic<bool> *running = nullptr);
void configure_channel(SoapySDR::Device *dev, int direction, double sample_rate, double freq_hz, double gain_db);
void safe_close_stream(SoapySDR::Device *dev, SoapySDR::Stream *&stream);
