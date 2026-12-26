/** @file read_temperature.c @brief Example: read one MAX31855 through any ws-io SPI device. */
#include <stdio.h>

#include <ws/drivers/max31855/max31855.h>

/* Stands in for the SPI adapter of your ws-hal library. Always answers 25.00 C / 24.50 C. */
static ws_io_error_t demo_transact(void *ctx, const ws_io_spi_segment_t *segments, size_t count,
                                   uint32_t timeout_ms)
{
    static const uint8_t k_frame[4] = { 0x01u, 0x90u, 0x18u, 0x80u };
    (void)ctx;
    (void)count;
    (void)timeout_ms;
    for (size_t i = 0u; i < segments[0].len; ++i) {
        segments[0].rx[i] = k_frame[i % 4u];
    }
    return WS_ERR_OK(ws_io_error_t);
}

int main(void)
{
    const ws_max31855_cfg_t cfg = { .spi = { .transact = demo_transact }, .timeout_ms = 10u };
    ws_max31855_t sensor = { 0 };
    ws_max31855_reading_t reading;
    if (WS_FAILED(ws_max31855_init(&sensor, &cfg)) ||
        WS_FAILED(ws_max31855_read(&sensor, &reading))) {
        return 1;
    }
    printf("%ld centi-C\n", (long)reading.thermocouple_centi_c);
    return (reading.thermocouple_centi_c == 2500) ? 0 : 1;
}
