/**
 * @file max31855.c
 * @brief MAX31855K driver implementation.
 */
#include <stddef.h>

#include <ws/drivers/max31855/max31855.h>

/* K-type range of the MAX31855K: -270.00 C .. +1372.00 C (datasheet Table 1). */
#define WS_MAX31855_TC_MIN_CENTI_C (-27000)
#define WS_MAX31855_TC_MAX_CENTI_C (137200)
#define WS_MAX31855_BIT_RESERVED_17 (1u << 17)
#define WS_MAX31855_BIT_FAULT (1u << 16)
#define WS_MAX31855_BIT_RESERVED_3 (1u << 3)

static int32_t s_sign_extend_14(uint32_t u14)
{
    if ((u14 & 0x2000u) != 0u) {
        return (int32_t)(u14 | 0xFFFFC000u);
    }
    return (int32_t)u14;
}

static int32_t s_sign_extend_12(uint32_t u12)
{
    if ((u12 & 0x0800u) != 0u) {
        return (int32_t)(u12 | 0xFFFFF000u);
    }
    return (int32_t)u12;
}

ws_max31855_error_t ws_max31855_decode_frame(uint32_t raw_frame, ws_max31855_reading_t *out)
{
    if (out == NULL) {
        return WS_ERR(ws_max31855_error_t, WS_MAX31855_BAD_CONFIG, WS_SEVERITY_RECOVERABLE,
                      "NULL reading output pointer", "max31855.decode");
    }

    *out = (ws_max31855_reading_t){
        .thermocouple_centi_c = 0,
        .internal_centi_c = 0,
        .raw_frame = raw_frame,
        .fault_bits = (uint8_t)(raw_frame & 0x07u),
    };

    /* Detect stuck-low / stuck-high SPI bus or floating MISO line. */
    if (raw_frame == 0x00000000u || raw_frame == 0xFFFFFFFFu) {
        return WS_ERR(ws_max31855_error_t, WS_MAX31855_SENSOR_NOISE, WS_SEVERITY_DEGRADED,
                      "MAX31855 bus stuck (all-0 or all-1 frame)", "max31855.decode");
    }

    /* Reserved bits D17 and D3 must always read 0 per MAX31855 Table 2. */
    if ((raw_frame & (WS_MAX31855_BIT_RESERVED_17 | WS_MAX31855_BIT_RESERVED_3)) != 0u) {
        return WS_ERR(ws_max31855_error_t, WS_MAX31855_SENSOR_NOISE, WS_SEVERITY_DEGRADED,
                      "MAX31855 reserved bit non-zero (EMI or framing noise)", "max31855.decode");
    }

    /* Decode internal cold-junction temperature D[15:4] (0.0625 C/LSB -> centi-C rounded). */
    const int32_t raw_int12 = s_sign_extend_12((raw_frame >> 4) & 0x0FFFu);
    const int32_t int_num = raw_int12 * 25;
    out->internal_centi_c = (int_num >= 0) ? ((int_num + 2) / 4) : ((int_num - 2) / 4);

    /* Decode thermocouple temperature D[31:18] (0.25 C/LSB -> exact centi-C). */
    const int32_t raw_tc14 = s_sign_extend_14((raw_frame >> 18) & 0x3FFFu);
    out->thermocouple_centi_c = raw_tc14 * 25;

    const bool fault_bit = (raw_frame & WS_MAX31855_BIT_FAULT) != 0u;
    const bool scv = (out->fault_bits & WS_MAX31855_FLAG_SCV) != 0u;
    const bool scg = (out->fault_bits & WS_MAX31855_FLAG_SCG) != 0u;
    const bool oc = (out->fault_bits & WS_MAX31855_FLAG_OC) != 0u;
    const bool any_flag = scv || scg || oc;

    /* D16 must equal (SCV | SCG | OC); any mismatch indicates corrupted bits. */
    if (fault_bit != any_flag) {
        return WS_ERR(ws_max31855_error_t, WS_MAX31855_SENSOR_NOISE, WS_SEVERITY_DEGRADED,
                      "MAX31855 fault-summary bit inconsistent with D[2:0]", "max31855.decode");
    }

    if (scv || scg) {
        return WS_ERR(ws_max31855_error_t, WS_MAX31855_SENSOR_SHORT, WS_SEVERITY_DEGRADED,
                      scv ? "thermocouple shorted to VCC (SCV)"
                          : "thermocouple shorted to GND (SCG)",
                      "max31855.decode");
    }

    if (oc) {
        return WS_ERR(ws_max31855_error_t, WS_MAX31855_SENSOR_OPEN, WS_SEVERITY_DEGRADED,
                      "thermocouple open circuit (OC)", "max31855.decode");
    }

    if (out->thermocouple_centi_c < WS_MAX31855_TC_MIN_CENTI_C ||
        out->thermocouple_centi_c > WS_MAX31855_TC_MAX_CENTI_C) {
        return WS_ERR(ws_max31855_error_t, WS_MAX31855_SENSOR_NOISE, WS_SEVERITY_DEGRADED,
                      "MAX31855 reading outside physical K-type range", "max31855.decode");
    }

    return WS_ERR_OK(ws_max31855_error_t);
}

ws_max31855_error_t ws_max31855_init(ws_max31855_t *dev, const ws_max31855_cfg_t *cfg)
{
    if (dev == NULL || cfg == NULL || cfg->spi.transact == NULL || cfg->timeout_ms == 0u) {
        return WS_ERR(ws_max31855_error_t, WS_MAX31855_BAD_CONFIG, WS_SEVERITY_RECOVERABLE,
                      "invalid MAX31855 handle or config", "max31855.init");
    }
    dev->cfg = *cfg;
    dev->initialized = true;
    return WS_ERR_OK(ws_max31855_error_t);
}

ws_max31855_error_t ws_max31855_read(ws_max31855_t *dev, ws_max31855_reading_t *out)
{
    if (dev == NULL || !dev->initialized || out == NULL) {
        return WS_ERR(ws_max31855_error_t, WS_MAX31855_BAD_CONFIG, WS_SEVERITY_RECOVERABLE,
                      "MAX31855 not initialized or NULL output", "max31855.read");
    }
    *out = (ws_max31855_reading_t){ 0 };

    uint8_t rx[4] = { 0u, 0u, 0u, 0u };
    if (WS_FAILED(ws_io_spi_transfer(&dev->cfg.spi, NULL, rx, sizeof(rx), dev->cfg.timeout_ms))) {
        return WS_ERR(ws_max31855_error_t, WS_MAX31855_SPI_COMM, WS_SEVERITY_DEGRADED,
                      "MAX31855 SPI read failed", "max31855.read");
    }
    const uint32_t frame = ((uint32_t)rx[0] << 24) | ((uint32_t)rx[1] << 16) |
                           ((uint32_t)rx[2] << 8) | (uint32_t)rx[3];
    return ws_max31855_decode_frame(frame, out);
}
