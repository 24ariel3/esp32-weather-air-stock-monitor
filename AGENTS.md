# Workspace Instructions (`esp32-weather-air-stock-monitor`)

## Project Structure & Module Organization
- **`firmware/`:** Self-contained ESP-IDF 5.4 project (`CMakeLists.txt`, `main/`, `components/`, `partitions.csv`, `sdkconfig.defaults`, `dependencies.lock`). `firmware/main/main.c` initializes hardware and tasks; `firmware/main/ui_updater.c` connects application data to LVGL. Feature code lives in `firmware/components/` (`bsp`, `display`, `bsec_bme680`, `wifi_connect`, `weather`, `stock_monitor`, `battery`, `device_server`, `time_manager`). `firmware/main/ui/` holds SquareLine-generated UI code; edit designs in `firmware/ui-studio/weather-air-stock-monitor/weather-air-stock-monitor.spj`.
- **`hardware/`:** EasyEDA interface PCB (`hardware/easyeda/weather-air-stock-monitor_pcb.eprj2`) and `hardware/pinout.xlsx` (`hardware/exports/` for exported PDFs/Gerbers).
- **`cad/`:** Active SolidWorks v3 enclosure assembly (`smartinfo_v3_assm.SLDASM`) and parts kept together at `cad/` root (preserves SolidWorks mates), printable STLs in `cad/exports/`, earlier iterations in `cad/v1/` and `cad/v2/`, and raw GrabCAD packs in gitignored `cad/downloads/`.
- **`docs/`:** Engineering specs in `docs/specs/` and datasheets/schematics in `docs/reference/` (vendor BSEC SDK archives live in gitignored `docs/reference/local/`).
- **`media/`:** Curated README screenshots (`*.png`) and animated flows (`*.gif`); raw photos/videos live in gitignored `media/raw/`.
- **`tools/`:** Host regression tests (`test_power_efficiency.py`), OTA helper/tests (`ota_update.ps1`, `test_ota.py`), and LUT plotting (`plot_battery_soc_lut.py`).

## Build, Test, and Development Commands

### Firmware (`firmware/`, stack: `ESP-IDF 5.4`)
Run from the repository root in an initialized ESP-IDF 5.4 shell:
- `idf.py -C firmware menuconfig` — set local options (Finnhub API key, OTA bearer token) in `firmware/sdkconfig`.
- `idf.py -C firmware build` — compile firmware and resolve managed components.
- `idf.py -C firmware -p COMx flash monitor` — flash the board and watch serial logs.
- `idf.py -C firmware reconfigure` — refresh CMake configuration after component or build-file changes.

### Host Regression & Tools
- `python tools/test_power_efficiency.py` — run host GCC regression checks (requires `gcc` on PATH and `IDF_PATH` or `firmware/build/project_description.json`).
- `python tools/plot_battery_soc_lut.py` — regenerate `firmware/build/battery_soc_lut.png` from firmware LUT constants.
- `.\tools\ota_update.bat DEVICE_IP` — upload `firmware/build/weather-air-stock-monitor.bin` over LAN OTA using `WEATHER_AIR_STOCK_MONITOR_OTA_TOKEN` or `firmware/sdkconfig`.

Local Windows `.bat` helpers (`tools/build_helper.bat`, `tools/flash_helper.bat`, etc.) use machine-specific ESP-IDF/`COM3` paths and are gitignored.

## Coding Style & Conventions
- Follow nearby C code: two-space indentation, `snake_case` functions and variables, uppercase macros, and matching `.c`/`.h` module names. Route LVGL updates through the existing UI update path with LVGL synchronization.
- Keep `CONFIG_COMPILER_OPTIMIZATION_DEBUG=y` (`-Og`) for reliable touch behavior.
- Never rename SolidWorks `.SLDPRT`/`.SLDASM` files outside SolidWorks.
- Windows PowerShell 5.1: chain dependent commands with `; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE };` (not `&&`).

## Security & Hybrid Git Hygiene
- Keep API keys, OTA bearer token (`firmware/sdkconfig`), proprietary `libalgobsec.a`, generated `firmware/build/` images, `firmware/managed_components/`, SolidWorks locks/backups (`~$*`, `Backup (*)*`), and local drop zones (`_local/`, `cad/downloads/`, `docs/reference/local/`, `media/raw/`) out of Git.
