# ESP32 Weather, Air & Stock Monitor (`esp32-weather-air-stock-monitor`)

## Overview

**Weather, Air & Stock Monitor** (`esp32-weather-air-stock-monitor`) is an ESP32 touch dashboard combining indoor environmental sensing, stock quotes, five-day weather forecasts and device settings. It uses **LVGL 9.1.0**, **ESP-IDF v5.4.0** and **SquareLine Studio**, with an always-on display and battery-aware operation.

<p align="center">
  <a href="media/device_photo.jpg">
    <img src="media/device_photo.jpg" alt="ESP32 Weather, Air & Stock Monitor running inside its 3D-printed enclosure" width="360">
  </a>
</p>

## UI Screenshots & Walkthrough

The touch interface combines weather, environmental sensing, stock quotes and device settings. Click any image or animation to view it at full `480x640` resolution (`2x` nearest-neighbor capture from the offscreen LVGL 9 simulator).

| Interactive walkthrough | Dashboard | Expanded details |
| --- | --- | --- |
| [<img src="media/hero_overview.gif" alt="Hero UI walkthrough expanding forecast and stock details and cycling all settings tabs" width="230">](media/hero_overview.gif) | [<img src="media/screen1_dashboard.png" alt="Main dashboard with Tel Aviv forecast, BME680 readings, market-open QCOM and VOO quotes and status bar" width="230">](media/screen1_dashboard.png) | [<img src="media/screen1_expanded.png" alt="Dashboard with expanded Day 1 forecast and VOO stock details" width="230">](media/screen1_expanded.png) |

- **Dashboard:** The header shows time, date, Wi-Fi status and battery percentage. Below it are a five-day forecast, an air-quality indicator, temperature, humidity, pressure, gas-related readings and two stock quotes with market-open ticker coloring and price changes. CO2-equivalent and VOC values are estimates provided by BSEC.
- **Expanded details:** Tapping any forecast day or stock card reveals extra metrics (current weather/UV/precipitation or previous close, daily high and daily low) while keeping the rest of the dashboard visible.

### Configuration Tabs

Tapping the header bar (or long-pressing a stock card or forecast strip) opens the tabbed settings screen with an on-screen keyboard (`Network`, `Stocks`, `Weather`) or brightness and battery counters (`Settings`).

| Network | Stocks | Weather | Settings |
| --- | --- | --- | --- |
| [<img src="media/screen2_network.png" alt="Network tab with scanned Wi-Fi dropdown, password field and on-screen keyboard" width="175">](media/screen2_network.png) | [<img src="media/screen2_stocks.png" alt="Stocks tab with ticker entry, slot selector and on-screen keyboard" width="175">](media/screen2_stocks.png) | [<img src="media/screen2_weather.png" alt="Weather tab showing Tel Aviv city search, coordinates and on-screen keyboard" width="175">](media/screen2_weather.png) | [<img src="media/screen2_settings.png" alt="Settings tab with brightness slider, battery millivolts and percentage, and runtime counters" width="175">](media/screen2_settings.png) |

## Contents

- [Features and Operation](#features-and-operation)
- [Hardware and Wiring](#hardware-and-wiring)
- [Battery Monitoring](#battery-monitoring)
- [Battery Power Efficiency](#battery-power-efficiency)
- [Software Architecture and UI Development](#software-architecture-and-ui-development)
- [Configuration and Calibration](#configuration-and-calibration)
- [Building and Firmware Updates](#building-and-firmware-updates)
- [Testing and Troubleshooting](#testing-and-troubleshooting)
- [Hardware Design Files and Tools](#hardware-design-files-and-tools)

## Features and Operation

### Interactive Touch Flows

| Wi-Fi setup | Change stock ticker | Change weather city | Brightness & runtime |
| --- | --- | --- | --- |
| [<img src="media/feature_wifi_setup.gif" alt="Scanning Wi-Fi networks, selecting an SSID, entering a password and connecting" width="175">](media/feature_wifi_setup.gif) | [<img src="media/feature_stock_change.gif" alt="Long-pressing a stock card, entering NVDA and refreshing the live quote" width="175">](media/feature_stock_change.gif) | [<img src="media/feature_weather_city.gif" alt="Long-pressing the forecast strip, changing Tel Aviv to London and refreshing the forecast" width="175">](media/feature_weather_city.gif) | [<img src="media/feature_settings.gif" alt="Dragging the brightness slider on the Settings tab with live battery and runtime counters" width="175">](media/feature_settings.gif) |

### Dashboard and Touch Controls

The dashboard shows time, Wi-Fi status and battery percentage. Network, Stocks, Weather and Settings tabs provide configuration through touch controls and an on-screen keyboard. Brightness is adjustable; the [power policy](#battery-power-efficiency) controls idle dimming.

### Environmental Readings

The Bosch BME680 and BSEC provide an air-quality index with accuracy indicators, CO2-equivalent and breath-VOC estimates, temperature, humidity, pressure and gas-related readings. Color-coded gauges summarize air quality. Displayed temperature and humidity use BSEC compensation; humidity is rounded to the nearest integer, with halves rounded upward and no math-library dependency. The underlying sensor values retain their precision.

### Stock Quotes and Market Status

Two configurable ticker symbols show price, percentage change, daily high/low and previous close. Price-change colors and direction indicators show gains or losses.

Ticker-symbol labels on the dashboard and expanded panels use `2ECC71` while the market is open and `BBDED6` while closed or time is not yet valid. Colors are checked at initialization and minute changes, independently of Wi-Fi and quote updates. At 16:00 New York time the labels show closed while the final scheduled quote is fetched. See [Network Scheduling](#network-scheduling) for market hours and refresh rules.

### Weather, Wi-Fi and Time

The five-day forecast includes high/low temperatures, precipitation, UV index and wind, with icons and expanded daily details. City search changes the forecast location. Background requests keep network work out of the touch UI.

The Wi-Fi screen supports scanning, network selection and saved credentials. NTP synchronizes time with timezone support. The status-bar Wi-Fi icon follows the connection state, so disconnected periods between scheduled sessions are expected. Opening the Network tab keeps Wi-Fi available until that tab is left.

## Hardware and Wiring

### Reference Hardware and Power

| Part | Reference setup |
| --- | --- |
| Microcontroller | ESP32 DevKit V1 / ESP-WROOM-32, 4 MB flash, no usable PSRAM detected |
| Display and touch | 240x320 ILI9341 SPI LCD with XPT2046 touch controller |
| Environmental sensor | Bosch BME680 on I2C |
| Battery | Two Panasonic NCR18650B cells in parallel |
| Power board | 18650 battery shield V8 with TP5602B |
| Power connections | Shield 5 V output to ESP32 VIN; ESP32 3V3 to LCD/BME680 VCC; shared GND |

Pin definitions are maintained in `firmware/components/bsp/include/bsp.h`. The tables below describe the reference wiring, including the disconnected LCD SDO used during touch validation.

### BME680 Wiring

| BME680 pin | Wire color | ESP32 DevKit V1 connection |
|---|---|---|
| SDA | Green | GPIO 21 |
| SCL | Yellow | GPIO 22 |
| GND | Black | GND |
| VCC | Red | 3V3 (3.3 V) |

### LCD and Touch Wiring

Share SCK and MOSI between the LCD and touch controller. In the working reference setup, touch T_DO connects directly to GPIO19 and LCD SDO is left disconnected. The LCD still receives display data through MOSI.

| LCD/touch pin | Wire color | ESP32 DevKit V1 connection |
|---|---|---|
| LCD_BACKLIGHT | Green | GPIO 4 |
| LCD_SPI_CLK | Blue | GPIO 18 |
| LCD_TOUCH_CLK | Blue | GPIO 18, bridged to LCD_SPI_CLK |
| LCD_SPI_MISO / SDO | Green (unused) | Disconnected |
| LCD_TOUCH_DO / T_DO | Green | GPIO 19, direct wire |
| LCD_SPI_MOSI | Yellow | GPIO 23 |
| LCD_TOUCH_DIN | Yellow | GPIO 23, bridged to LCD_SPI_MOSI |
| LCD_DC | Blue | GPIO 32 |
| LCD_RST | White | GPIO 26 |
| LCD_SPI_CS | Green | GPIO 25 |
| LCD_TOUCH_CS | White | GPIO 13 |
| LCD_TOUCH_INT | Yellow | GPIO 27 |
| GND | Black | GND |
| VCC | Red | 3V3 (3.3 V) |

### Battery Interface Pins

| Signal | ESP32 connection | Interface connection |
| --- | --- | --- |
| Battery sense | GPIO34, ADC1 channel 6, `BSP_BAT_SENSE` | White wire from R1/R2/C1 midpoint |
| Charger sense | GPIO35, ADC1 channel 7, `BSP_CHARGER_SENSE` | R3/R4/C2 midpoint |
| Shield keep-alive | GPIO33, `BSP_BAT_KEEP_ALIVE` | R5 to the 2N3904 base |

### Interface PCB Wiring

J1 connects to the V8 shield on the left; J2 connects to the ESP32 on the right. All GND symbols join the same ground connection between J1 pin 4 and J2 pin 4.

```text
+--------------------------------------------------------------------+
|              WEATHER-AIR-STOCK-MONITOR INTERFACE PCB               |
|                                                                    |
| J1: TO V8 SHIELD                              J2: TO ESP32         |
|                                                                    |
| BATTERY VOLTAGE                                                    |
|                                                                    |
| 1 BAT+ --[R1 100k]--+------------------------- 1 GPIO34            |
|                     |                                              |
|                     +--[R2 100k]-- GND                             |
|                     |                                              |
|                     +--|| C1 100nF-- GND                           |
|                                                                    |
|                                                                    |
| CHARGER PRESENCE                                                   |
|                                                                    |
| 2 CHG_IN_5V --[R3 100k]--+---------------------- 2 GPIO35          |
|                          |                                         |
|                          +--[R4 33k]-- GND                         |
|                          |                                         |
|                          +--|| C2 100nF-- GND                      |
|                                                                    |
|                                                                    |
| ELECTRONIC BUTTON PRESS                                            |
|                                                                    |
| 3 POWER_UP_KEY -----------+                                        |
|                           |                                        |
|                   +-------C-------+                                |
|                   |               |                                |
|                   |  Q1 2N3904    B----+--[R5 10k]-- 3 GPIO33      |
|                   |               |    |                           |
|                   +-------E-------+    |                           |
|                           |        [R6 100k]                       |
|                           |            |                           |
|                          GND          GND                          |
|                                                                    |
| COMMON GROUND                                                      |
|                                                                    |
| 4 GND ----------------------------------------- 4 GND              |
|                                                                    |
+--------------------------------------------------------------------+
```

`BAT+` is the raw battery-positive tap. `CHG_IN_5V` is the external charger's input, not the shield's boosted 5 V output. `POWER_UP_KEY` connects to shield KEY (TP5602B pin 17), in parallel with the manual button. Use shield output GND, not the battery-holder negative lug. The Q1 drawing identifies electrical connections; verify the actual transistor pinout before soldering.

Use 1% divider resistors and 100 nF ceramic capacitors near the ADC connections. At 4.2 V BAT+, GPIO34 should see about 2.1 V; at 5 V charger input, GPIO35 should see about 1.24 V. Verify these voltages before connecting the ESP32. Never connect raw BAT+, charger VIN or KEY directly to a GPIO. See the [off-state limitation](#battery-interface-limitations) before relying on complete power-off isolation.

## Battery Monitoring

### Voltage and Percentage

Battery voltage is sampled every ten seconds using GPIO34. Each sample averages 32 back-to-back ADC conversions, applies ADC calibration and scales the divider voltage by two.

Percentage estimates **usable energy remaining above a nominal 3.0 V cutoff**. Its reference is the [University of Bayreuth NCR18650B dataset](https://zenodo.org/records/8369275): the median of 92 discharge curves at 0.05C (approximately 160-170 mA per cell) and 25°C. Trapezoidal integration of voltage against SOC gives energy; the cumulative energy at 3.0 V is subtracted, then the remainder is normalized at the full-SOC endpoint. The median curve crosses 3.0 V at about 1.692% raw SOC and reaches about 4.1771 V at full SOC. No assumed internal-resistance correction is applied.

For reproducibility, the source files are `pocv_dc.csv` (MD5 `485ea0795d373c2ec19bca93643130bb`) and `pocv_soc.csv` (MD5 `02e4d69ca3600f3f72a3c1ff86203ba4`). The voltage CSV contains 5,000 SOC rows and 92 cell columns. The derived firmware table has 25 points at 50 mV intervals from 3,000 to 4,200 mV, stored in tenths of a percent. Integer interpolation rounds once to the final percentage, with clamps at 0% and 100%. Rounding can display 0% above 3.0 V or 100% below 4.2 V. This is a provisional reference rather than a calibration of this device's load; temperature, ageing, charging and converter losses affect accuracy. Energy percentage does not guarantee the same percentage of future runtime.

Before the LUT, a rolling median of five successful battery samples rejects isolated disturbances, followed by exponential smoothing that moves one quarter toward the median each update. The first successful reading seeds the filter; startup uses available samples. Sustained changes typically settle over one to two minutes, with about 150 seconds allowed for a 100 mV step to settle within 5 mV. Errors leave filter state unchanged; reboot starts fresh. Charger detection and shield KEY control use their independent, unfiltered path.

Settings retain the latest raw millivolts alongside the filtered energy percentage; the status bar shows that same percentage without a `%` symbol. The raw value can still fluctuate. The [plotting tool](#hardware-design-files-and-tools) reads the firmware table directly and shows its voltage-to-percentage mapping before temporal filtering.

Each successful battery read has a `BATTERY` debug record with monotonic time, raw/median/filtered mV, percentage and confirmed charger state (or `unknown` at startup). Normal builds remain at INFO. To capture these records, set maximum and default log verbosity to Debug in `idf.py -C firmware menuconfig` for a diagnostic build; runtime tag selection alone cannot restore compiled-out messages. Restore INFO for normal operation and endurance measurements.

### Charger Presence and Runtime Counters

Charger presence is sampled once per second through GPIO35. Two consecutive readings at or above 0.8 V confirm connected; two at or below 0.4 V confirm disconnected. These thresholds apply at the ADC pin, after the divider. The intervening range retains the last confirmed state.

When external charger power is detected, the raw-voltage label shows `Charging`; percentage calculation continues unchanged. This detects input power, not charging current, so the label also applies when a connected battery is full.

Current and previous battery-run counters use `HH:MM:SS`. The current counter accumulates powered-on time while disconnected from the charger. Reconnecting saves a nonzero run as the previous counter and resets the current one. NVS stores changed counters once per minute and on confirmed charger-state changes, then restores them after reboot. Time while the ESP32 is unpowered is not counted; an abrupt power loss can discard roughly the last minute if saves have otherwise succeeded.

## Battery Power Efficiency

The display stays enabled, and touch remains responsive. The tables distinguish consumption reductions from changes that support reliable low-power operation; individual measures do not have isolated runtime measurements.

### Software Measures

| Measure | Implemented behavior and purpose |
| --- | --- |
| Idle backlight dimming | After 30 seconds without touch, cap brightness at 20%, or retain a lower user setting. Touch restores the selected brightness; data updates do not reset inactivity. |
| Minute-aligned dashboard updates | Use `HH:MM` and refresh clock/date and environmental widgets together on minute boundaries, reducing redraws and SPI transfers. Display the first real sensor sample promptly. |
| Avoid unchanged UI writes | Update label text and backlight duty only when their values change, avoiding redundant work. |
| Lower idle LVGL activity | Group idle refresh, touch and animation work around one pass per second. Restore 33 ms periods on interaction; GPIO27 interrupts the idle wait immediately. |
| Remove frequent tick callbacks | Read LVGL time from `esp_timer` instead of a recurring 2 ms timer. Enforce a nonzero task wait to avoid a busy loop. |
| Dynamic CPU frequency | Scale between 10 and 80 MHz according to power-management requirements. |
| Automatic light sleep | Use tickless idle and release the display's no-light-sleep lock at the same 30-second timeout used for dimming and slow LVGL polling. GPIO27 wakes the ESP32 on touch; interaction holds the lock during the next active interval. |
| Selectable sensor waits | Rounded-up BSEC waits are enabled with `BSEC_USE_ROUNDED_WAIT=1` so short waits block instead of spinning. The previous timing remains selectable for comparison. See the [BSEC timing guide](firmware/components/bsec_bme680/README.md#bsec-timing-comparison). LP sensing and heater settings are unchanged. |
| Quieter routine logging | Keep normal logs at INFO and move recurring UI/LVGL timing messages to DEBUG. Slow-handler warnings remain enabled; assertions and 10-80 MHz CPU scaling are retained. |
| Stop unused Wi-Fi | Stop the radio between sessions when no owner needs it. Retain `WIFI_PS_MAX_MODEM` power saving while connected. |
| Consolidate Wi-Fi sessions | Share clock-aligned windows for stock, weather and time work, rather than letting separate periodic tasks reconnect independently. |
| Market-aware stock refresh | Use five-minute stock windows during market hours and hourly weather/time windows outside them. See the detailed schedule below. |
| Shorter stock requests | Remove the two-second pause between quotes and reuse one certificate-verified HTTPS connection when supported. Release that client before weather starts. |
| Faster reconnection | Remember the last successful AP channel in RAM for that SSID. Try it first on reconnection, with normal scanning fallback when the router changes channels. |
| Reuse housekeeping and batch saves | Use the existing UI timer for battery monitoring; save changed runtime counters once per minute and on charger transitions, rather than every second. BSEC state is saved at clock-hour boundaries after time becomes valid; see the [calibration save schedule](firmware/components/bsec_bme680/README.md#calibration-save-schedule). |

One idle LVGL pass per second is **not** the total system wakeup rate. BME680/BSEC remains in LP mode with approximately three-second processing; charger, runtime and network-status housekeeping remains once per second; battery voltage is sampled every ten seconds. Visible settings counters can redraw each second. These retained activities and asynchronous events can still wake the CPU or update the display.

### Network Scheduling

- **Boot and manual requests:** Sync immediately after boot, including stocks outside market hours. Explicit manual requests also run immediately.
- **Market windows:** With valid time, refresh stocks Monday-Friday on five-minute boundaries from 09:30 through the final 16:00 quote in New York. Market-open status itself excludes 16:00. US EST/EDT is calculated from UTC independently of the display timezone; holidays and early closes are ignored.
- **Hourly work:** Weather and NTP share hourly `:00` windows, joining stock work when due together. Outside market hours, automatic windows are hourly.
- **Clock recovery and failures:** Without valid time, use five-minute NTP recovery windows and defer HTTPS. Failed stock work waits for an eligible market window or another manual request; weather/NTP retries join existing windows without creating extra radio wakeups.
- **Wi-Fi holds:** Startup keeps Wi-Fi available for 60 seconds. The Network tab keeps its hold until you leave it, with no inactivity timeout. Switching tabs or unloading Screen2 releases that UI hold; scans, synchronization and OTA keep their independent holds until finished. Leaving Network open intentionally prevents the normal radio-off periods, including while the display is dimmed.

Stock requests share one HTTPS client where the server permits persistence. A failed reused transport receives one fresh-connection retry; HTTP errors such as 429 are not immediately retried. Network work is sequential, and the stock client is destroyed before weather starts to release TLS memory.

### Hardware Measures and Supporting Changes

| Measure | Benefit and validation status |
| --- | --- |
| NORMAL mode with electronic KEY presses | GPIO33 and the 2N3904 allow periodic button presses instead of relying on the shield's continuous HOLD load. Keep-alive operation is confirmed, with a completed user-reported 84.5-hour battery run; the saving from this measure alone has not been isolated. |
| Avoid the HOLD resistor load | The reference shield's resistor is **62 Ω**, marked `620`. At the observed approximately 5 V across it, `P = V² / R` is about **0.40 W**. This is calculated resistor dissipation, not a measured whole-device saving. HOLD continues drawing this load until switched to NORMAL. |
| Remove shield indicator LEDs | The user has physically removed the V8 indicator LEDs, eliminating their continuous LED load. Their current and isolated runtime benefit have not been measured. |
| Disable unused shield auxiliary regulator | The user disconnected VIN on the shield's AMS1117 and verified that its auxiliary 3 V rail is unpowered. This modification was made after the 84.5-hour reference run; its isolated saving remains unmeasured. |
| High-value sensing dividers | The 100 kΩ + 100 kΩ battery divider and 100 kΩ + 33 kΩ charger divider keep sensing current low. Their 100 nF capacitors filter ADC noise; no separate runtime gain has been measured. |
| Backlight continuity in sleep | RC_FAST and LEDC keep-alive preserve PWM while the CPU sleeps. The [SDK fix](#pwm-and-light-sleep-sdk-fix) prevents the known idle flicker. |
| Quiet backlight PWM | 25 kHz with 8-bit resolution fixes audible buzzing. The 100% setting is continuously on. This is a confirmed noise fix, not a claimed energy saving. |

The ESP32 DevKit's own 3.3 V regulator remains in use; its replacement/bypass and alternative BSEC sampling modes are not implemented.

### Battery Shield Keep-Alive

See [Interface PCB Wiring](#interface-pcb-wiring) for the transistor connections. GPIO33 starts LOW, then goes HIGH for 200 ms every 20 seconds on battery power. HIGH pulls KEY LOW through the transistor. Two `esp_timer` instances use the existing timer task and allow automatic light sleep between pulse edges; they do not reset display inactivity or change brightness. The first pulse occurs 20 seconds after initialization or re-enabling.

Confirmed charger presence stops pulses and immediately releases KEY, including when the battery is full. Charger disconnection resumes pulses after the existing two-sample debounce. An ADC error resumes pulses conservatively; two fresh connected readings are needed to stop them again.

Electronic keep-alive has been confirmed working on the reference device, including a completed user-reported 84.5-hour battery run in NORMAL mode. Retain the manual button and HOLD mode for recovery. A firmware stall while HIGH can hold KEY longer than intended.

### Battery Runtime History

These are cumulative, user-reported runtime observations with **two Panasonic NCR18650B cells in parallel**, not controlled measurements of individual features. Exact firmware identifiers were not recorded for every run.

| Build stage | Relevant features available in that stage | Reported runtime |
| --- | --- | ---: |
| Original reference | Before the dedicated power-saving work | Approximately **19 hours** |
| Initial power-saving builds | Idle dimming, scheduled/aligned Wi-Fi sessions and reduced idle UI activity | Almost **28 hours** |
| Minute-update and light-sleep build | Adds minute-aligned dashboard updates, frequency scaling and automatic light sleep | Approximately **28 hours** |
| Market-aware build | Adds market-hours scheduling, roughly one-second idle LVGL activity and shorter stock sessions | Approximately **32.5 hours** |
| Keep-alive build | Adds electronic KEY pulses enabling NORMAL-mode operation without the continuous 62-ohm HOLD load; also includes quiet backlight PWM | **84.5 hours** (3 days, 12 hours, 30 minutes); completed run reported 2026-11-08 |
| Latest tested setup | Shared 30-second dim/idle timeout, rounded BSEC waits, quieter timing logs and AP channel hints; retains `-Og` and includes the shield auxiliary-regulator VIN disconnection | **90 hours, 50 minutes** (3 days, 18 hours, 50 minutes); completed run reported 2026-11-12 |

The two approximately 28-hour observations are separate reports; they do not establish an isolated gain or lack of gain from light sleep. The completed NORMAL-mode run increased runtime from 32.5 to 84.5 hours: **52 hours / 160%**, or **2.60 times** the previous runtime. Compared with the original 19-hour reference, the overall increase is **65.5 hours / approximately 345%**, or **4.45 times** the runtime. The 32.5-hour reference used **HOLD mode**; these comparisons do not isolate individual software or hardware changes.

The latest reported run of **90 hours, 50 minutes** is the longest so far: **6 hours, 20 minutes / approximately 7.5%** longer than the 84.5-hour reference, and **5 hours, 10 minutes** short of four full days. Its exact firmware hash was not recorded with the result; individual hardware and software contributions remain unisolated.

For future comparisons, record brightness, touch activity, weekday/market-hour exposure, Wi-Fi conditions, battery condition and shield mode. Measure the entire battery pack's energy when comparing hardware changes: a meter at the shield's 5 V output excludes the shield's own HOLD load and conversion losses. These results are reference observations, not guaranteed runtimes.

The earlier report of more than 48 hours with over 50% indicated belonged to the now-completed 84.5-hour run. Indicated battery percentage remains an estimate and cannot establish remaining runtime. Shield-LED removal is confirmed, but its contribution has not been isolated from the other changes.

The shield auxiliary-regulator VIN disconnection was performed after the 84.5-hour run and is included in the later combined setup. The 90-hour, 50-minute result does not isolate its saving from the firmware changes.

## Software Architecture and UI Development

The project follows a modular component-based architecture:

- **`firmware/main/main.c`**: Application entry point, hardware initialization, and task creation.
- **`firmware/main/ui_updater.c`**: Connects application data to widgets through the existing LVGL update path and synchronization.
- **`firmware/main/network_sync.c`**: Coordinates scheduled and manual network work and Wi-Fi ownership.
- **`firmware/main/ui/`**: SquareLine Studio generated UI code (Screens, Widgets, Styles).
- **`firmware/components/`**:
  - `bsec_bme680`: Handles BME680 sensor reading and BSEC algorithm processing.
  - `stock_monitor`: Fetches stock quotes and owns market-hours rules, using `time_manager` for New York time conversion.
  - `weather`: API client for weather data.
  - `wifi_connect`: Robust Wi-Fi state machine.
  - `device_server`: Authenticated local HTTP server for OTA uploads and device status.
  - `time_manager`: SNTP synchronization and timezone conversion.
  - `battery`: ADC battery/charger sensing, shield keep-alive, charge estimates and persistent runtime counters.
  - `display`: LCD, touch input, backlight and LVGL task integration.
  - `bsp`: Shared peripheral buses and board pin definitions.

Stock, weather and time synchronization run sequentially in one background task. This keeps network calls out of the UI task and avoids overlapping TLS allocations.

### Customizing the UI

The UI is designed using **SquareLine Studio**. The project file is located at:
`firmware/ui-studio/weather-air-stock-monitor/weather-air-stock-monitor.spj`

To modify the UI:

1. Open the `.spj` file in SquareLine Studio.
2. Make your changes (add screens, widgets, animations).
3. Export the project to `firmware/main/ui/` (ensure the export path is set correctly in Project Settings). Keep generated files as exported; add runtime behavior in `firmware/main/ui_updater.c`.

## Configuration and Calibration

### API Key and Local Settings

The project uses **Kconfig** for sensitive or adjustable settings.

1. Run the configuration menu:
   ```bash
   idf.py -C firmware menuconfig
   ```
2. Navigate to **Component config -> Stock Monitor Configuration**.
3. Enter your **Finnhub API Key**.
4. Save and Exit.

Keep API keys and device-specific settings in local `firmware/sdkconfig`; do not commit credentials or generated firmware images. Wi-Fi credentials are entered through the screen and saved in NVS.

### OTA Authentication

In `idf.py -C firmware menuconfig`, open **Device Server** and configure a random 64-character hexadecimal bearer token. Generate one with:

```powershell
python -c "import secrets; print(secrets.token_hex(32))"
```

Keep it in local `firmware/sdkconfig`; an empty or invalid token disables the server. The upload helper can instead read the matching token from `WEATHER_AIR_STOCK_MONITOR_OTA_TOKEN`. Keep the device token consistent across builds. See [OTA Updates on Local Wi-Fi](#ota-updates-on-local-wi-fi) for upload and network-security requirements.

### Environmental Heat Compensation

The BSEC integration supplies a fixed `+1.5` degrees Celsius enclosure heat-source
offset. BSEC uses it to reduce compensated temperature and recalculate compensated
relative humidity; raw sensor readings remain unchanged. This adds to BSEC's own
sensor-heater compensation, rather than changing the display values directly.
See [BME680 component calibration](firmware/components/bsec_bme680/README.md#enclosure-heat-compensation)
for the constant to adjust and reference-measurement guidance.

The offset was reduced from +3.5 to +1.5 degrees Celsius after switching from HOLD
to NORMAL mode with GPIO33 keep-alive. This avoids the continuous 62-ohm HOLD
resistor load, removing a heat source inside the enclosure.

The LCD uses the compensated temperature and humidity. Recheck this fixed offset after changes to enclosure heat or the power arrangement.

## Building and Firmware Updates

### Prerequisites

- An initialized **ESP-IDF v5.4.0** shell and Python 3.x.
- The BSEC library files described in the [BME680 component guide](firmware/components/bsec_bme680/README.md#required-files).
- The [PWM/light-sleep SDK fix](#pwm-and-light-sleep-sdk-fix), which is outside this repository and must be retained when reproducing the current firmware.

### Build and USB Flash

Normal builds use `CONFIG_COMPILER_OPTIMIZATION_DEBUG=y` (`-Og`). On the reference
device, an `-O2` build woke the backlight on touch but did not respond to UI taps;
flashing the same source with matching settings and `-Og` restored touch. Keep
`-Og` until a hardware-validated fix is available. The root cause and any energy
benefit from `-O2` have not been established. The task-function wrapper remains
disabled to match the validated comparison image; assertions stay enabled.

`firmware/sdkconfig.defaults` supplies this policy for new configurations. Existing local
`firmware/sdkconfig` files must also select Debug (`-Og`) in Compiler options; changing
defaults alone does not override an existing selection.

Run from the repository root:

```powershell
idf.py -C firmware build
idf.py -C firmware -p COMx flash monitor
```

Replace `COMx` with the connected board's serial port. Use `idf.py -C firmware reconfigure` after component or build-file changes. The repository's local batch helpers contain machine-specific paths; an initialized ESP-IDF shell avoids that dependency.

`firmware/partitions.csv` provides two 1,984 KiB OTA application slots in 4 MB flash. NVS and PHY data keep their original addresses. Ordinary application updates preserve NVS credentials, configuration, runtime counters and sensor state; do not use `erase-flash` when preserving them.

### OTA Updates on Local Wi-Fi

The `device_server` component provides authenticated `POST /ota` and `GET /status`
on port 80. A reusable worker and its 8 KiB stack/4 KiB transfer buffer are reserved
at startup, so runtime heap fragmentation cannot prevent those allocations.
Status requests remain available during an update. Wi-Fi logs and diagnostic
commands are not implemented yet.

For the first installation:

1. Configure the [OTA bearer token](#ota-authentication) before building.
2. Run `idf.py -C firmware build` and `idf.py -C firmware -p COMx flash` (replace `COMx` with your serial port).
   This installs the bootloader,
   partition table, OTA metadata, and application. Do not use `erase-flash`;
   existing NVS settings and sensor state are preserved.
3. Connect using the Wi-Fi screen once. The device remembers the last successful
   network and attempts a non-blocking reconnection on subsequent boots.
4. Find the device IP in the `got ip:` serial message or your router's DHCP list.
   A DHCP reservation keeps the address stable.

For subsequent updates, open the device's **Network** tab and confirm it is connected; this keeps Wi-Fi available for the upload. Build the firmware and use the Windows batch helper:

```powershell
idf.py -C firmware build
.\tools\ota_update.bat DEVICE_IP
```

Replace `DEVICE_IP` with your device's address. The helper defaults to
`firmware\build\weather-air-stock-monitor.bin`; an optional second argument selects another application:
`tools\ota_update.bat DEVICE_IP "path\to\weather-air-stock-monitor.bin"`.
It uses `WEATHER_AIR_STOCK_MONITOR_OTA_TOKEN` when set, otherwise reads the token from local
`firmware/sdkconfig`, without printing it. It checks readiness, uploads, and verifies that
the exact build is confirmed in the other slot after reboot. A rollback or failed
verification returns a nonzero exit code. No ESP-IDF shell is needed to upload an
already-built image; Windows PowerShell and `curl.exe` are required.

Alternatively, run these PowerShell commands from the repository root
in an initialized ESP-IDF shell, replacing `<device-ip>`:

```powershell
idf.py -C firmware build
$env:WEATHER_AIR_STOCK_MONITOR_OTA_TOKEN = (Select-String '^CONFIG_DEVICE_SERVER_AUTH_TOKEN="([^"]*)"$' firmware/sdkconfig).Matches[0].Groups[1].Value
curl.exe --noproxy '*' --fail-with-body -H "Authorization: Bearer $env:WEATHER_AIR_STOCK_MONITOR_OTA_TOKEN" -H "Content-Type: application/octet-stream" --data-binary "@firmware/build/weather-air-stock-monitor.bin" "http://<device-ip>/ota"
```

Send only the application `.bin`, as raw bytes, not a multipart upload, bootloader,
or merged flash image. Keep the token the same across builds. HTTP is unencrypted:
use a trusted LAN and do not forward this service to the internet. Firmware images
also contain the token and should be kept private.

After acceptance the device restarts, reconnects, and checks startup health:

```powershell
curl.exe --noproxy '*' --fail-with-body -H "Authorization: Bearer $env:WEATHER_AIR_STOCK_MONITOR_OTA_TOKEN" "http://<device-ip>/status"
```

Status includes `version`, `build_hash`, `slot`, `pending_verify`, `ota_phase`,
`received`, `total`, `ota_error`, `free_heap`, and `largest_free_block` (bytes).
Boot state follows ESP-IDF's numeric OTA state.
A pending image is confirmed after successful device-server/UI initialization,
30 seconds of operation, and a BSEC sample no older than 10 seconds.
Internet services are not health checks.
Startup failure requests rollback; a reset before confirmation also rolls back.
Further uploads are rejected while boot verification or another upload is active.

Failed, oversized, incompatible, interrupted, or stalled uploads do not select a
new boot slot. Uploads have a 180-second deadline. Keep power stable during updates.
Ordinary OTA changes application firmware only; bootloader/partition layout changes
still require USB. Changes to NVS formats must remain compatible with rollback.

## Testing and Troubleshooting

### Host Regression Checks

Run after an ESP-IDF build, or with `IDF_PATH` set, and host GCC on PATH:

```powershell
python tools/test_power_efficiency.py
```

The script compiles current production C functions with mocked RTOS, LVGL and HTTP APIs. Checks cover US DST, scheduling/retries, idle wake timing, backlight duty, HTTP cleanup, quote parsing, dashboard formatting, BSEC inputs and shield KEY timing/charger transitions. Generated harnesses stay in `firmware/build/power-efficiency-tests/`.

Host checks do not establish physical touch latency, actual sleep entry, server connection reuse, shield button recognition or battery runtime. Firmware changes also require `idf.py -C firmware build` and device checks for the affected behavior.

### OTA Regression Checks

Hardware regression checks (the `--update` option writes both slots and reboots):

```powershell
python tools/test_ota.py <device-ip> --image firmware/build/weather-air-stock-monitor.bin --update
```

Add `--timeout-test` to test the three-minute stalled-upload deadline. The script
uses only the Python standard library and reads `WEATHER_AIR_STOCK_MONITOR_OTA_TOKEN` from the
environment. It also tests invalid images, wrong project/chip, authentication,
concurrent requests, and interrupted transfers.
Add `--batch-helper` on Windows to test the batch helper's argument/token checks
and perform an upload with reboot verification using the token in local `firmware/sdkconfig`.

### PWM and Light-Sleep SDK Fix

ESP-IDF 5.4 builds currently rely on a local SDK fix: `s_sleep_sub_mode_ref_cnt` in the SDK's `components/esp_hw_support/sleep_modes.c` must use `RTC_SLOW_ATTR` rather than `RTC_FAST_ATTR`. This change is outside this repository; retain it when reproducing the build to avoid the known idle backlight flicker.

The application uses a sleep-compatible PWM clock and keeps the backlight running during light sleep. GPIO27 uses low-level wake with its interrupt masked until touch release; held presses continue through the LVGL input timer. Check prolonged idle operation and repeated touch/drag gestures on hardware after changing this path. OTA startup confirmation occurs before normal idle sleep and does not validate these behaviors.

### Battery Interface Limitations

The ADC dividers remain connected to their sources and can back-power an unpowered ESP32. The filter capacitors do not provide off-state isolation; the NPN isolates KEY but not the ADC paths. Full-off isolation requires a separate hardware change.

After changing the shield or pulse timing, verify GPIO33/KEY and test NORMAL mode during prolonged idle, Wi-Fi activity, charger insertion/removal and reboot. Keep HOLD mode available if pulses are missed, and remember that a stuck HIGH output can hold KEY longer than intended.

### Connectivity, Touch and Recovery

- **OTA device unreachable:** Open the Network tab and confirm connection; normal power saving switches Wi-Fi off between sessions. If recovery over Wi-Fi is unavailable, flash known-good firmware over USB.
- **Touch not responding:** If touch wakes the backlight but UI taps fail after a build change, first verify that Compiler options selects Debug (`-Og`). The reference device recovered after reverting `-O2`. Also check the [LCD and Touch Wiring](#lcd-and-touch-wiring), particularly the separate chip-select lines and direct T_DO-to-GPIO19 connection with LCD SDO disconnected.
- **Sleep-related regression:** Disabling `CONFIG_PM_ENABLE` allows a recovery build. Keep `CONFIG_GPIO_CTRL_FUNC_IN_IRAM=y` for the level-triggered touch ISR.

## Hardware Design Files and Tools

- `cad/`: Active v3 SolidWorks enclosure assembly (`smartinfo_v3_assm.SLDASM`) and parts, with printable STLs in `cad/exports/` and earlier iterations in `cad/v1/` and `cad/v2/`.
- `docs/reference/`: Board pinouts, battery-shield and sensor/display schematics and datasheets (local vendor BSEC SDK archives belong in gitignored `docs/reference/local/`).
- `hardware/easyeda/weather-air-stock-monitor_pcb.eprj2` and `hardware/pinout.xlsx`: Interface PCB design project and wiring spreadsheet.
- `media/`: Curated hardware photo (`device_photo.jpg`), `480x640` UI PNG screenshots, and touch-annotated animated GIFs generated by `tools/render_ui_media.py`.
- `tools/render_ui_media.py`: Build and run the host offscreen LVGL 9 UI simulator (`tools/ui_sim/`) to regenerate the `480x640` PNGs and GIFs in `media/`. Requires MinGW `gcc` on PATH, Python 3.x, Pillow, and resolved `firmware/managed_components/lvgl__lvgl/`.
- `tools/plot_battery_soc_lut.py`: Plot the programmed voltage-to-charge estimate. Requires Python and Matplotlib; run from the repository root:

  ```powershell
  python -m pip install matplotlib
  python tools/plot_battery_soc_lut.py
  ```

  The image is written to `firmware/build/battery_soc_lut.png`. The script reads the LUT and range constants from the firmware source. This plots the programmed usable-energy estimate, not a measured device discharge test.

See [Testing and Troubleshooting](#testing-and-troubleshooting) for regression checks. Temporary SolidWorks lock files (`~$*`) and CAD/PCB editor backups are local artifacts and should not be committed.
