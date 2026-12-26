/**
 * @file max31855.h
 * @brief MAX31855K thermocouple-to-digital converter (cold-junction compensated, SPI read-only).
 *
 * MCU-neutral: the chip is reached through a ws_io_spi_device_t. Configure that device for SPI
 * mode 0 at 5 MHz or less.
 *
 * Timing (datasheet Rev 5): wait 200 ms after power-up before the first read. The chip converts
 * in the background, up to 100 ms each, and updates its output only while chip select is high,
 * so reading more often than every 100 ms returns the previous result again.
 *
 * Frame layout (datasheet 19-5793 Rev 5, Table 2):
 *   D[31:18] thermocouple, 0.25 C/LSB   D17 reserved 0   D16 fault summary
 *   D[15:4]  cold junction, 0.0625 C/LSB   D3 reserved 0   D2 SCV   D1 SCG   D0 OC
 */
#ifndef WS_WS_DRIVERS_MAX31855_H
#define WS_WS_DRIVERS_MAX31855_H

#include <stdbool.h>
#include <stdint.h>

#include <ws/error/error.h>
#include <ws/io/spi.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Fault flags as they appear in D[2:0]. */
#define WS_MAX31855_FLAG_OC (1u << 0)
#define WS_MAX31855_FLAG_SCG (1u << 1)
#define WS_MAX31855_FLAG_SCV (1u << 2)

typedef enum {
    WS_MAX31855_OK = 0,
    WS_MAX31855_BAD_CONFIG, /**< NULL argument, unbound SPI device, or read before init. */
    WS_MAX31855_SENSOR_OPEN, /**< Thermocouple disconnected. */
    WS_MAX31855_SENSOR_SHORT, /**< Thermocouple shorted to GND or VCC. */
    WS_MAX31855_SENSOR_NOISE, /**< Corrupt frame, stuck bus, or impossible temperature. */
    WS_MAX31855_SPI_COMM, /**< The SPI transfer itself failed. */
} ws_max31855_err_t;
WS_ERROR_TYPE(ws_max31855_err_t, ws_max31855_error_t);

typedef struct {
    int32_t thermocouple_centi_c; /**< Hot junction in C * 100 (0.25 C steps). */
    int32_t internal_centi_c; /**< Cold junction in C * 100 (0.0625 C steps, rounded). */
    uint32_t raw_frame; /**< The 32-bit frame as received. */
    uint8_t fault_bits; /**< D[2:0]: SCV | SCG | OC. */
} ws_max31855_reading_t;

typedef struct {
    ws_io_spi_device_t spi; /**< Mode 0, <= 5 MHz, chip select active low. */
    uint32_t timeout_ms; /**< Longest time one read may take (>= 1). */
} ws_max31855_cfg_t;

/** @brief One sensor. Declare as many as the board has; treat the fields as private. */
typedef struct {
    ws_max31855_cfg_t cfg;
    bool initialized;
} ws_max31855_t;

/** @brief Bind a sensor to its SPI device. Does not touch the hardware. */
ws_max31855_error_t ws_max31855_init(ws_max31855_t *dev, const ws_max31855_cfg_t *cfg);

/** @brief Read and decode one frame. @p out keeps the raw frame even when a fault is returned. */
ws_max31855_error_t ws_max31855_read(ws_max31855_t *dev, ws_max31855_reading_t *out);

/** @brief Decode a frame without hardware access. */
ws_max31855_error_t ws_max31855_decode_frame(uint32_t raw_frame, ws_max31855_reading_t *out);

#ifdef __cplusplus
}
#endif

#endif /* WS_WS_DRIVERS_MAX31855_H */
