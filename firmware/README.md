# SmartInfo7 Firmware

ESP-IDF v5.4.0 firmware for the **SmartInfo** ESP32 touch dashboard (`LVGL 9.1.0` + `SquareLine Studio` + `Bosch BSEC` / `BME680`).

- **Project Overview & Wiring:** [`../README.md`](../README.md)
- **PCB & Pinout:** [`../hardware/`](../hardware/)
- **Datasheets & Reference Docs:** [`../docs/reference/`](../docs/reference/)
- **BSEC Component Setup:** [`components/bsec_bme680/README.md`](components/bsec_bme680/README.md)

## Build & Flash

Run from the repository root in an initialized ESP-IDF 5.4 shell:

```powershell
idf.py -C firmware menuconfig
idf.py -C firmware build
idf.py -C firmware -p COMx flash monitor
```

## Notes
- Keep local API keys (Finnhub) and the OTA bearer token inside `firmware/sdkconfig` (gitignored); commit shared defaults in `firmware/sdkconfig.defaults`.
- Place proprietary `libalgobsec.a` in `firmware/components/bsec_bme680/lib/` (gitignored; vendor SDK archives belong in `docs/reference/local/bsec/`).
- Edit the GUI design in `firmware/ui-studio/SmartInfo_5/smartInfo5.spj` and export UI files to `firmware/main/ui/`.
