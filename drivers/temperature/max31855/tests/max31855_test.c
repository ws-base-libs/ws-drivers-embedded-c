/** @file max31855_test.c @brief Host tests for the MAX31855 driver, on a scripted SPI device. */
#include <stdio.h>
#include <string.h>

#include <ws/drivers/max31855/max31855.h>

static int s_checks = 0;
static int s_failures = 0;

static void check(int cond, const char *desc)
{
    s_checks++;
    if (!cond) {
        s_failures++;
        fprintf(stderr, "FAIL: %s\n", desc);
    }
}

static uint32_t pack(int32_t tc_quarters, int32_t int_sixteenths, uint8_t faults)
{
    const uint32_t summary = ((faults & 0x07u) != 0u) ? (1u << 16) : 0u;
    return ((((uint32_t)tc_quarters) & 0x3FFFu) << 18) | summary |
           ((((uint32_t)int_sixteenths) & 0x0FFFu) << 4) | (faults & 0x07u);
}

static void check_decode(uint32_t frame, ws_max31855_err_t code, int32_t tc, int32_t internal,
                         const char *desc)
{
    ws_max31855_reading_t r = { 0 };
    const ws_max31855_error_t err = ws_max31855_decode_frame(frame, &r);
    check(err.code == code, desc);
    check(r.raw_frame == frame, "raw frame kept");
    if (code == WS_MAX31855_OK) {
        check(r.thermocouple_centi_c == tc && r.internal_centi_c == internal, desc);
    }
}

static void test_decode(void)
{
    /* Conversions, including the datasheet Table 4 and 5 examples. */
    check_decode(pack(100, 392, 0u), WS_MAX31855_OK, 2500, 2450, "25.00 C / 24.50 C");
    check_decode(pack(983, 481, 0u), WS_MAX31855_OK, 24575, 3006, "245.75 C / 30.0625 C");
    check_decode(pack(0, 400, 0u), WS_MAX31855_OK, 0, 2500, "0 C / 25 C");
    check_decode(pack(-1, -16, 0u), WS_MAX31855_OK, -25, -100, "-0.25 C / -1 C");
    check_decode(pack(-1000, -321, 0u), WS_MAX31855_OK, -25000, -2006, "-250 C / -20.0625 C");
    check_decode(pack(5488, 400, 0u), WS_MAX31855_OK, 137200, 2500, "1372 C upper limit");

    check_decode(pack(0, 400, WS_MAX31855_FLAG_OC), WS_MAX31855_SENSOR_OPEN, 0, 0, "OC");
    check_decode(pack(0, 400, WS_MAX31855_FLAG_SCG), WS_MAX31855_SENSOR_SHORT, 0, 0, "SCG");
    check_decode(pack(0, 400, WS_MAX31855_FLAG_SCV), WS_MAX31855_SENSOR_SHORT, 0, 0, "SCV");

    const uint32_t valid = pack(100, 400, 0u);
    check_decode(0x00000000u, WS_MAX31855_SENSOR_NOISE, 0, 0, "bus stuck low");
    check_decode(0xFFFFFFFFu, WS_MAX31855_SENSOR_NOISE, 0, 0, "bus stuck high");
    check_decode(valid | (1u << 17), WS_MAX31855_SENSOR_NOISE, 0, 0, "reserved D17");
    check_decode(valid | (1u << 3), WS_MAX31855_SENSOR_NOISE, 0, 0, "reserved D3");
    check_decode(valid | (1u << 16), WS_MAX31855_SENSOR_NOISE, 0, 0, "summary without a flag");
    check_decode(valid | WS_MAX31855_FLAG_OC, WS_MAX31855_SENSOR_NOISE, 0, 0, "flag, no summary");
    check_decode(pack(5489, 400, 0u), WS_MAX31855_SENSOR_NOISE, 0, 0, "above 1372 C");
    check_decode(pack(-1081, 400, 0u), WS_MAX31855_SENSOR_NOISE, 0, 0, "below -270 C");
    check(ws_max31855_decode_frame(valid, NULL).code == WS_MAX31855_BAD_CONFIG, "NULL output");
}

typedef struct {
    uint32_t frame;
    ws_io_err_t fail;
    uint32_t calls;
    uint32_t timeout_ms;
} fake_chip_t;

static ws_io_error_t fake_transact(void *ctx, const ws_io_spi_segment_t *segments, size_t count,
                                   uint32_t timeout_ms)
{
    fake_chip_t *chip = (fake_chip_t *)ctx;
    chip->calls++;
    chip->timeout_ms = timeout_ms;
    check(count == 1u && segments[0].tx == NULL && segments[0].len == 4u,
          "a read is 4 bytes and sends nothing");
    if (chip->fail != WS_IO_OK) {
        return WS_ERR(ws_io_error_t, chip->fail, WS_SEVERITY_DEGRADED, "scripted", "fake");
    }
    for (size_t i = 0u; i < 4u; ++i) {
        segments[0].rx[i] = (uint8_t)(chip->frame >> (24u - (8u * i)));
    }
    return WS_ERR_OK(ws_io_error_t);
}

static void test_device(void)
{
    fake_chip_t chip_a = { .frame = pack(722, 432, 0u) };
    fake_chip_t chip_b = { .frame = pack(-1, 400, 0u) };
    const ws_max31855_cfg_t cfg_a = { .spi = { .transact = fake_transact, .ctx = &chip_a },
                                      .timeout_ms = 10u };
    const ws_max31855_cfg_t cfg_b = { .spi = { .transact = fake_transact, .ctx = &chip_b },
                                      .timeout_ms = 20u };
    ws_max31855_t a = { 0 };
    ws_max31855_t b = { 0 };
    ws_max31855_reading_t r;

    check(ws_max31855_read(&a, &r).code == WS_MAX31855_BAD_CONFIG, "read before init");
    ws_max31855_cfg_t bad = cfg_a;
    bad.timeout_ms = 0u;
    check(ws_max31855_init(&a, &bad).code == WS_MAX31855_BAD_CONFIG, "zero timeout");
    bad = cfg_a;
    bad.spi.transact = NULL;
    check(ws_max31855_init(&a, &bad).code == WS_MAX31855_BAD_CONFIG, "unbound SPI");
    check(ws_max31855_init(NULL, &cfg_a).code == WS_MAX31855_BAD_CONFIG, "NULL handle");
    check(ws_max31855_init(&a, NULL).code == WS_MAX31855_BAD_CONFIG, "NULL config");
    check(chip_a.calls == 0u, "init and refused reads never touch the bus");

    /* Two sensors side by side. */
    check(WS_OK(ws_max31855_init(&a, &cfg_a)) && WS_OK(ws_max31855_init(&b, &cfg_b)), "init both");
    check(WS_OK(ws_max31855_read(&a, &r)) && r.thermocouple_centi_c == 18050, "sensor A");
    check(WS_OK(ws_max31855_read(&b, &r)) && r.thermocouple_centi_c == -25, "sensor B");
    check(chip_a.calls == 1u && chip_b.calls == 1u, "each read used its own chip");
    check(chip_a.timeout_ms == 10u && chip_b.timeout_ms == 20u, "timeouts passed through");
    check(ws_max31855_read(&a, NULL).code == WS_MAX31855_BAD_CONFIG, "NULL output");

    static const ws_io_err_t k_failures[] = { WS_IO_BUSY, WS_IO_TIMEOUT, WS_IO_BUS_ERROR };
    for (size_t i = 0u; i < 3u; ++i) {
        chip_a.fail = k_failures[i];
        (void)memset(&r, 0xFF, sizeof(r));
        check(ws_max31855_read(&a, &r).code == WS_MAX31855_SPI_COMM, "transfer failure");
        check(r.thermocouple_centi_c == 0 && r.raw_frame == 0u, "no stale data after a failure");
    }
}

int main(void)
{
    test_decode();
    test_device();
    printf("max31855_test: %d checks, %d failures: %s\n", s_checks, s_failures,
           s_failures == 0 ? "PASS" : "FAIL");
    return s_failures == 0 ? 0 : 1;
}
