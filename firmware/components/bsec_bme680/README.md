# BSEC BME680 Component

This component integrates the Bosch BSEC library for the BME680 sensor.
Because the BSEC library is proprietary, you must download it from Bosch Sensortec and place the files here manually.

## Required Files

1.  **Download BSEC Software**:
    Go to [Bosch Sensortec BSEC Downloads](https://www.bosch-sensortec.com/software-tools/software/bsec/) and download the package.

2.  **Copy Headers**:
    Copy the following header files from the BSEC package (usually in `algo/normal_version/inc` or similar) to `firmware/components/bsec_bme680/include/`:
    *   `bsec_interface.h`
    *   `bsec_datatypes.h`

    Also copy the BME68x sensor API headers if needed (or ensure they are available):
    *   `bme68x.h` (if using BME68x driver)
    *   `bme68x_defs.h`

3.  **Copy Library**:
    Copy the precompiled library for ESP32 (check `algo/normal_version/bin/esp32` or similar) to `firmware/components/bsec_bme680/lib/`:
    *   `libalgobsec.a`

## Structure

*   `include/`: Header files (BSEC API + `bsec_integration.h`).
*   `lib/`: Static library `libalgobsec.a`.
*   `src/`: Integration source code.

## BSEC Timing Comparison

`BSEC_USE_ROUNDED_WAIT` in `src/bsec_integration.c` selects the wait between
BSEC calls. It is currently `1` to use the newer wait that rounds up to FreeRTOS
ticks. Set it to `0` to select the previous implementation for a timing comparison,
then rebuild and flash.

The startup log reports the selected mode. The previous wait rounds down and can
yield without blocking for sub-tick waits, increasing CPU activity. LP sampling,
the sensor-delay callback and saved calibration remain unchanged by this switch.

## One-Time Calibration Reset

Before restoring calibration, the firmware checks the `cal_reset_v1` byte in
the `bsec_storage` NVS namespace. If absent, it deletes only `state`, commits
that deletion, then saves and commits the reset marker. BSEC starts fresh with
the existing 3.3 V / 3-second / 28-day profile and saves its new state on clock hours
under the same `state` key. Wi-Fi settings and battery counters are unaffected.

Subsequent restarts and OTA updates retain the newly learned calibration. If a
reset storage operation fails, the BSEC task stops before loading or saving state;
the reset can safely retry after a restart. A power cut before the marker is
persisted may repeat the reset, before new calibration has started.

For another deliberate reset, change `BSEC_NVS_KEY_RESET_DONE` to a new marker
such as `cal_reset_v2`, then rebuild and flash. Keep that marker unchanged on
later builds. The startup log reports reset completion or that it was already
completed. Erasing all NVS also removes the marker.

## Calibration Save Schedule

Calibration saves wait for `time_manager_has_valid_time()`. The first valid
clock observation schedules the next whole hour: starting at 14:23 gives saves
around 15:00, 16:00 and 17:00. There is no boot-relative fallback or immediate
save when accuracy reaches 3. Other NVS writes retain their own schedules.

The existing BSEC task attempts a save after measurement processing on its first
cycle in the new hour's HH:00 minute, normally within approximately three seconds
of the boundary. UTC hour identifiers also align with Israel's clock-hour
boundaries, including DST, without changing the display timezone.

Each boundary is attempted once. Storage failures are logged and retried at the
next scheduled hour. A correction that skips the HH:00 minute causes no catch-up
writes; a backward correction reinitializes the observed hour without an immediate
save. Loss of valid time suspends saves until the clock is valid again. Neither
clock synchronization nor this scheduler resets the saved calibration.

## Enclosure Heat Compensation

`BSEC_HEAT_SOURCE_OFFSET_C` in `src/bsec_integration.c` supplies an additional
`+1.5` degrees Celsius to `BSEC_INPUT_HEATSOURCE` when BSEC requests that input.
BSEC subtracts this value when calculating compensated temperature and uses the
corrected temperature to calculate compensated relative humidity. Raw temperature
and humidity inputs remain unchanged; no separate UI offset is applied.

The positive offset represents excess enclosure heat, in addition to the
sensor-heater correction already handled by the loaded BSEC profile. It is a
fixed calibration value: verify it against an ambient reference after the device
has warmed up in its normal enclosure and power mode. Adjust the constant and
rebuild if the thermal setup changes. Saved BSEC state and LP sampling are retained.
