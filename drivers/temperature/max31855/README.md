# max31855

MAX31855K K-type thermocouple converter over SPI.

- **Wire up:** SPI mode 0, 5 MHz or less, 3.3 V only (absolute maximum supply 4.0 V). MOSI is unused.
- **Use:** see [examples/read_temperature.c](examples/read_temperature.c). Create one `ws_max31855_t` per chip.
- **Units:** hundredths of a degree Celsius.

## Quirks

- **Wait 200 ms after power-up** before the first read. The first conversion may be inaccurate before that.
- **New data arrives at most every 100 ms.** The chip converts in the background while chip select is high. Reading faster returns the previous result again.
- **Readings above 1372 °C are rejected** as noise, because that is the end of the K-type range.
- **Use an ungrounded probe.** A grounded one reports `SENSOR_SHORT`.
- **A probe that fell out still reads a valid room temperature.** The chip cannot detect that. The application must compare heating with temperature rise.
- An all-zero frame is treated as a stuck bus. It would also mean exactly 0 °C on both junctions, which is rejected on purpose.
