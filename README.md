# openhasp-mvp
Minimal Viable Project for openHASP testing

## Tooling and Framework

- ESP IDF 6.1.1
- Board Manager 0.7.6
- LVGL 9.6.1

## Services and testing

- LVGL display and touch
- WiFi / networking
- HTTP(S) and WS(s)
- MQTT(S)
- LittleFS flash
- SD Card (FAT)
- FTP (optional)

## Tested hardware

The Actions CI/CD compiles for over 80+ boards.

Not all are owned and tested yet, I have a handful on the test bench:
- CYD ESP32-8040S043C (@fvanroie)
- CYD ESP32-8040S050C (@fvanroie)
- CYD ESP32-8040S070C (@fvanroie)
- Makerfabs ESP32-S3 Parallel TFT 4.0" (@fvanroie)
- Wireless-Tag WT32-SC01 Plus (@fvanroie)

## Contributing

If you want to add/test a new device, please open an issue with the board title. This will serve as a tasl, follow-up, collaboration and support hub.
When a hardware board is working using the [Espressif Board Manager](https://board-manager.espressif.com/) ([Guide](https://docs.espressif.com/projects/esp-board-manager/en/latest/index.html)), it can be merged via PR.

## Donate

Please contribute back or donate to the project in oder to keep it expanding.
When you get value from these board configuration, your support is greatly appreciated!

[![Paypal donation](https://img.shields.io/badge/Paypal-donate-00457C?style=for-the-badge&logo=paypal)](https://www.paypal.com/donate/?business=E76SN28JLZCXU&currency_code=EUR)
[![Buy a coffee](https://img.shields.io/badge/Kofi-donate-FF5E5B?style=for-the-badge&logo=kofi)](https://ko-fi.com/openhasp)
[![Buy me a coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-donate-FFDD00?style=for-the-badge&logo=buymeacoffee)](https://www.buymeacoffee.com/aktdCofU)
