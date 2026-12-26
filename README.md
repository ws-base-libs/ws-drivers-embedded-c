# ws-drivers-embedded-c

Component drivers in C17 that work on any MCU. **[CATALOG.md](CATALOG.md) lists what exists**; read it on `main`, because a project's local copy is frozen at the version it pins.

Drivers reach the hardware through [`ws-io-embedded-c`](https://github.com/ws-base-libs/ws-io-embedded-c). They never include a HAL, so each one builds for every MCU whose HAL has a `ws-io` adapter.

## Use a driver

1. Add `ws-error-embedded-c`, then `ws-io-embedded-c`, then this repo. The order matters: each needs the ones before it.

   ```cmake
   add_subdirectory(path/to/ws-error-embedded-c)
   add_subdirectory(path/to/ws-io-embedded-c)
   add_subdirectory(path/to/ws-drivers-embedded-c)
   ```

2. Link the target from the catalog, e.g. `target_link_libraries(app PRIVATE ws-driver-max31855)`. Unused drivers are not built.
3. Pass the driver a `ws_io_spi_device_t` from your HAL.

## Add a driver

1. Pick a category and name using only `a-z`, `0-9` and `_`. Create `drivers/<category>/<name>/` with `README.md`, `include/ws/drivers/<name>/<name>.h`, `src/<name>.c`, `tests/<name>_test.c` and at least one example.
2. Add `ws_add_driver(<category> <name>)` to `CMakeLists.txt` and an entry to `catalog.json`.
3. Run `scripts/catalog.sh`, then `scripts/catalog.sh --check`. CI runs the check too.

Only reusable parts belong here. Pin maps, product rules and safety limits stay in the project.

## Change a driver without breaking its users

- Add, do not alter: new functions, or new config fields where zero keeps the old behaviour.
- Existing tests must pass unmodified. If one has to change, the change is breaking.
- A breaking change needs a new major version of this repo and a line in `CHANGELOG.md`.

## Test

```sh
cmake -S . -B build -G Ninja -DWS_ERROR_DIR=<ws-error-embedded-c> -DWS_IO_DIR=<ws-io-embedded-c>
cmake --build build && ctest --test-dir build --output-on-failure
```

## Licence

MIT, see [LICENSE](LICENSE).
