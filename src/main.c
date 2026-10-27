#include <SoapySDR/Device.h>
#include <SoapySDR/Formats.h>
#include <stdio.h> //printf
#include <stdlib.h> //free
#include <stdint.h>
#include <complex.h>
#include <math.h>

#define URI_TX "usb:3.2.5"
#define URI_RX "usb:6.3.5"

int main(void)
{

    SoapySDRKwargs args_tx = {};
    SoapySDRKwargs_set(&args_tx, "driver", "plutosdr");
    SoapySDRKwargs_set(&args_tx, "uri", URI_TX);
    SoapySDRKwargs_set(&args_tx, "direct", "1");
    SoapySDRKwargs_set(&args_tx, "timestamp_every", "1920");
    SoapySDRKwargs_set(&args_tx, "loopback", "0");
    SoapySDRDevice *sdr_tx = SoapySDRDevice_make(&args_tx);
    SoapySDRKwargs_clear(&args_tx);

    if (sdr_tx == NULL)
    {
        printf("TX: SoapySDRDevice_make fail: %s\n", SoapySDRDevice_lastError());
        return EXIT_FAILURE;
    }

    // ============================================================
    // *** ИЗМЕНЕНО: создание RX-устройства ***
    // ============================================================
    SoapySDRKwargs args_rx = {};
    SoapySDRKwargs_set(&args_rx, "driver", "plutosdr");
    SoapySDRKwargs_set(&args_rx, "uri", URI_RX);
    SoapySDRKwargs_set(&args_rx, "direct", "1");
    SoapySDRKwargs_set(&args_rx, "timestamp_every", "1920");
    SoapySDRKwargs_set(&args_rx, "loopback", "0");
    SoapySDRDevice *sdr_rx = SoapySDRDevice_make(&args_rx);
    SoapySDRKwargs_clear(&args_rx);

    if (sdr_rx == NULL)
    {
        printf("RX: SoapySDRDevice_make fail: %s\n", SoapySDRDevice_lastError());
        SoapySDRDevice_unmake(sdr_tx);
        return EXIT_FAILURE;
    }

    // ============================================================
    // *** ИЗМЕНЕНО: RX настройки — на sdr_rx ***
    // ============================================================
    if (SoapySDRDevice_setSampleRate(sdr_rx, SOAPY_SDR_RX, 0, 1e6) != 0)
    {
        printf("setSampleRate rx fail: %s\n", SoapySDRDevice_lastError());
    }
    if (SoapySDRDevice_setFrequency(sdr_rx, SOAPY_SDR_RX, 0, 800e6, NULL) != 0)
    {
        printf("setFrequency rx fail: %s\n", SoapySDRDevice_lastError());
    }

    // ============================================================
    // *** ИЗМЕНЕНО: TX настройки — на sdr_tx ***
    // ============================================================
    if (SoapySDRDevice_setSampleRate(sdr_tx, SOAPY_SDR_TX, 0, 1e6) != 0)
    {
        printf("setSampleRate tx fail: %s\n", SoapySDRDevice_lastError());
    }
    if (SoapySDRDevice_setFrequency(sdr_tx, SOAPY_SDR_TX, 0, 800e6, NULL) != 0)
    {
        printf("setFrequency tx fail: %s\n", SoapySDRDevice_lastError());
    }
    printf("SoapySDRDevice_getFrequency tx: %lf\n", SoapySDRDevice_getFrequency(sdr_tx, SOAPY_SDR_TX, 0));

    // Настройка каналов и стримов
    size_t channels[] = {0};
    size_t channel_count = sizeof(channels) / sizeof(channels[0]);

    // ============================================================
    // *** ИЗМЕНЕНО: rxStream — на sdr_rx ***
    // ============================================================
    SoapySDRStream *rxStream = SoapySDRDevice_setupStream(sdr_rx, SOAPY_SDR_RX, SOAPY_SDR_CS16, channels, channel_count, NULL);
    if (rxStream == NULL)
    {
        printf("setupStream rx fail: %s\n", SoapySDRDevice_lastError());
        SoapySDRDevice_unmake(sdr_tx);
        SoapySDRDevice_unmake(sdr_rx);
        return EXIT_FAILURE;
    }

    // Gain на RX-устройстве
    if(SoapySDRDevice_setGain(sdr_rx, SOAPY_SDR_RX, channels[0], 30.0) !=0 ){
        printf("setGain rx fail: %s\n", SoapySDRDevice_lastError());
    }

    // Gain на TX-устройстве
    if(SoapySDRDevice_setGain(sdr_tx, SOAPY_SDR_TX, channels[0], -40.0) !=0 ){
        printf("setGain tx fail: %s\n", SoapySDRDevice_lastError());
    }

    // ============================================================
    // *** ИЗМЕНЕНО: txStream — на sdr_tx ***
    // ============================================================
    SoapySDRStream *txStream = SoapySDRDevice_setupStream(sdr_tx, SOAPY_SDR_TX, SOAPY_SDR_CS16, channels, channel_count, NULL);
    if (txStream == NULL)
    {
        printf("setupStream tx fail: %s\n", SoapySDRDevice_lastError());
        SoapySDRDevice_unmake(sdr_tx);
        SoapySDRDevice_unmake(sdr_rx);
        return EXIT_FAILURE;
    }

    // ============================================================
    // *** ИЗМЕНЕНО: MTU — с каждого устройства отдельно ***
    // ============================================================
    size_t rx_mtu = SoapySDRDevice_getStreamMTU(sdr_rx, rxStream);
    size_t tx_mtu = SoapySDRDevice_getStreamMTU(sdr_tx, txStream);
    printf("MTU - TX: %lu, RX: %lu\n", tx_mtu, rx_mtu);

    int16_t tx_buff[2*tx_mtu];
    int16_t rx_buffer[2*rx_mtu];

    // Заполнение tx_buff синусоидой 100 кГц
    for (size_t i = 0; i < tx_mtu; i++)
    {
        double t = (double)i / 1e6;
        double freq = 100e3;
        tx_buff[2*i]     = (int16_t)(2000 * cos(2 * M_PI * freq * t));
        tx_buff[2*i + 1] = (int16_t)(2000 * sin(2 * M_PI * freq * t));
    }

    // timestamp-паттерн (как в оригинале)
    for(size_t i = 0; i < 2; i++)
    {
        tx_buff[0 + i] = 0xffff;
        tx_buff[10 + i] = 0xffff;
    }

    // ============================================================
    // *** ИЗМЕНЕНО: activateStream — на разных устройствах ***
    // ============================================================
    SoapySDRDevice_activateStream(sdr_rx, rxStream, 0, 0, 0);
    SoapySDRDevice_activateStream(sdr_tx, txStream, 0, 0, 0);

    //here goes
    printf("Start test...\n");
    const long  timeoutUs = 400000;

    long long last_time = 0;

    FILE *file = fopen("txdata.pcm", "w");

    size_t iteration_count = 100;

    for (size_t buffers_read = 0; buffers_read < iteration_count; buffers_read++)
    {
        void *rx_buffs[] = {rx_buffer};
        int flags;
        long long timeNs;

        // ============================================================
        // *** ИЗМЕНЕНО: readStream — с sdr_rx ***
        // ============================================================
        int sr = SoapySDRDevice_readStream(sdr_rx, rxStream, rx_buffs, rx_mtu, &flags, &timeNs, timeoutUs);
        if (sr < 0)
        {
            printf("readStream failed: %d, error: %s\n", sr, SoapySDRDevice_lastError());
            continue;
        }

        printf("Buffer: %lu - Samples: %i, Flags: %i, Time: %lli, TimeDiff: %lli\n", buffers_read, sr, flags, timeNs, timeNs - last_time);
        fwrite(rx_buffer, 2* rx_mtu * sizeof(int16_t), 1, file);
        last_time = timeNs;

        // Обновляем timestamp-паттерн (как в оригинале)
        long long tx_time = timeNs + (4 * 1000 * 1000);
        for(size_t i = 0; i < 8; i++)
        {
            uint8_t tx_time_byte = (tx_time >> (i * 8)) & 0xff;
            tx_buff[2 + i] = tx_time_byte << 4;
        }

        // ============================================================
        // *** ИЗМЕНЕНО: writeStream — на sdr_tx.
        //     Часы TX и RX независимы, поэтому НЕ используем
        //     SOAPY_SDR_HAS_TIME (иначе TX уйдёт "в прошлое"). ***
        // ============================================================
        void *tx_buffs[] = {tx_buff};
        if( (buffers_read == 2) ){
            printf("buffers_read: %zu\n", buffers_read);
            flags = 0;   // без SOAPY_SDR_HAS_TIME
            int st = SoapySDRDevice_writeStream(sdr_tx, txStream, (const void * const*)tx_buffs, tx_mtu, &flags, 0, timeoutUs);
            if ((size_t)st != tx_mtu)
            {
                printf("TX Failed: %i\n", st);
            }
        }
    }
    fclose(file);

    // ============================================================
    // *** ИЗМЕНЕНО: cleanup для обоих устройств ***
    // ============================================================
    SoapySDRDevice_deactivateStream(sdr_rx, rxStream, 0, 0);
    SoapySDRDevice_deactivateStream(sdr_tx, txStream, 0, 0);

    SoapySDRDevice_closeStream(sdr_rx, rxStream);
    SoapySDRDevice_closeStream(sdr_tx, txStream);

    SoapySDRDevice_unmake(sdr_rx);
    SoapySDRDevice_unmake(sdr_tx);

    for (size_t j = 0; j < channel_count; j++)
    {
        printf("Checking channel %zu\n", j);
    }

    printf("test complete!\n");

    return EXIT_SUCCESS;
}