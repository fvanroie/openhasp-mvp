# ESP32-P4 Silicon Revisions

## Overview

ESP32-P4 boards may contain different silicon generations, depending on the manufacturing batch:

- **ESP32-P4 v1.x** – Early silicon generation.
- **ESP32-P4 v3.x** – Revised silicon generation.

These two silicon generations are not firmware-compatible. ESP-IDF requires selecting the appropriate silicon family at compile time.

The same board model may be manufactured with either silicon revision. Therefore, the board model or purchase date alone cannot reliably determine which firmware to use.

We maintain two firmware configurations to support both generations.

## 1. Identifying the silicon revision

Use `esptool` to identify the actual chip installed on the board.

With esptool 5.x:

    esptool --port /dev/ttyUSB0 chip-id

Example output:

    esptool v5.5.0
    Connected to ESP32-P4 on /dev/ttyUSB0:
    Chip type:          ESP32-P4 (revision v1.3)
    Features:           Dual Core + LP Core, 400MHz
    Crystal frequency:  40MHz
    MAC:                xx:xx:xx:xx:xx:xx

The important field is:

    Chip type: ESP32-P4 (revision v1.3)

Interpretation:

| Detected revision | Silicon family | Firmware configuration |
|---|---|---|
| v1.x | Pre-v3 | `esp32p4.v1` |
| v3.0 and later | v3.x | `esp32p4.v3` |

Always use the detected silicon revision rather than assuming a revision based on the board model or manufacturing date.

## 2. Why are two configurations necessary?

ESP-IDF provides the following configuration option:

    CONFIG_ESP32P4_SELECTS_REV_LESS_V3

This option selects the silicon family for which the firmware is compiled.

The two silicon generations have hardware and register differences. ESP-IDF therefore treats them as mutually exclusive firmware targets.

| Configuration | Target |
|---|---|
| `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=y` | ESP32-P4 v1.x |
| `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n` | ESP32-P4 v3.x |

This is a compile-time selection, not a runtime compatibility switch.

A firmware image built for v1.x cannot be assumed to work on v3.x silicon, or vice versa.

## 3. SDK configuration files

We maintain separate default configuration files:

    configs/
    ├── sdkconfig.defaults.esp32p4.v1
    └── sdkconfig.defaults.esp32p4.v3

### ESP32-P4 v1.x

File: `configs/sdkconfig.defaults.esp32p4.v1`

    # Target ESP32-P4 silicon revisions earlier than v3.0
    CONFIG_ESP32P4_SELECTS_REV_LESS_V3=y

    # Minimum supported revision: v1.0
    CONFIG_ESP32P4_REV_MIN_0=y
    CONFIG_ESP32P4_REV_MIN_1=n
    CONFIG_ESP32P4_REV_MIN_100=n

This configuration supports early ESP32-P4 silicon, including revision v1.3.

### ESP32-P4 v3.x

File: `configs/sdkconfig.defaults.esp32p4.v3`

    # Target ESP32-P4 silicon revisions v3.0 and later
    CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n

Configure the minimum supported v3.x revision according to the supported hardware population.

Check the available minimum revision options in the ESP-IDF version used by the project.

Important: The minimum supported revision and silicon-family selection are separate settings.

The display selection option does not change the chip revision configuration.

## 4. Building the firmware

Build both firmware variants from the same source tree.

Use separate build directories to prevent configuration contamination.

### Build for ESP32-P4 v1.x

    idf.py -B build-p4-v1 \
        -D SDKCONFIG_DEFAULTS=configs/sdkconfig.defaults.esp32p4.v1 \
        build

### Build for ESP32-P4 v3.x

    idf.py -B build-p4-v3 \
        -D SDKCONFIG_DEFAULTS=configs/sdkconfig.defaults.esp32p4.v3 \
        build

The resulting firmware images should be distributed with explicit revision identifiers.

For example:

    firmware-esp32p4-v1.bin
    firmware-esp32p4-v3.bin

### Important: sdkconfig persistence

ESP-IDF uses `sdkconfig` as the effective project configuration. Values already present in an existing `sdkconfig` can override defaults.

Therefore:

- Always use separate build directories.
- Do not share generated `sdkconfig` files between variants.
- Verify the effective configuration when changing defaults.
- Keep the two firmware build configurations independent.

## 5. Selecting the correct firmware

The flashing procedure should identify the silicon revision before selecting the firmware image.

    Connect board
         |
         v
    Run esptool chip-id
         |
         v
    Read chip revision
         |
         +-------------------+
         |                   |
         v                   v
      ESP32-P4            ESP32-P4
       v1.x                 v3.x
         |                   |
         v                   v
    firmware-v1.bin     firmware-v3.bin
         |                   |
         +---------+---------+
                   |
                   v
              Flash firmware

esptool also checks the chip ID and supported revision information encoded in firmware image headers when flashing at the appropriate bootloader offset.

The firmware image should have revision limits consistent with its intended silicon family.

This provides an additional safeguard against accidentally flashing an incompatible image.

The bootloader also performs chip revision compatibility checks at boot time.

## 6. Manufacturing date considerations

The manufacturer has confirmed that the same board model may contain either ESP32-P4 silicon generation.

Espressif announced the v3.x generation in 2026 and subsequently published an EOL transition plan for v1.3 silicon.

However, the announcement and EOL timeline do not establish an exact date when all v1.x inventory disappeared from the supply chain.

Existing stock can continue to be assembled into boards after chip production has transitioned.

The following timeline is therefore only a guideline:

| Board manufacturing period | Expected silicon | Confidence |
|---|---|---|
| Before May 2026 | v1.x likely | Indicative |
| May–June 2026 | v1.x or v3.x | Uncertain |
| July 2026 onwards | v3.x increasingly likely | Indicative |

These dates must not be used to select firmware automatically.

The actual silicon revision reported by esptool is the authoritative source.

## 7. Development and maintenance policy

To support both board generations:

- Maintain one application source tree.
- Maintain two ESP-IDF configurations.
- Build two firmware variants.
- Keep separate build directories.
- Detect the actual silicon revision before flashing.
- Select the corresponding firmware automatically.
- Never assume silicon revision from the board model or purchase date.

This avoids maintaining separate application branches while ensuring that each silicon generation receives compatible firmware.

## References

- ESP-IDF documentation: https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/
- esptool documentation: https://docs.espressif.com/projects/esptool/en/latest/esp32p4/
- Espressif ESP32-P4: https://www.espressif.com/en/products/socs/esp32-p4
