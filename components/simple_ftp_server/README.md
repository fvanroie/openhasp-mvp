# simple_ftp_server

FTP server for **ESP-IDF** (port of [SimpleFTPServer](https://github.com/xreef/SimpleFTPServer) by Renzo Mischianti).

- Network: **lwIP sockets** (you bring up WiFi / Ethernet yourself)
- Files: **POSIX VFS** — SPIFFS, LittleFS, FAT, SD (you mount it yourself and specify `base_path`)
- Runs a FreeRTOS task in the background (analogous to `handleFTP()` in `loop()`)

Original (Arduino): https://www.mischianti.org/2020/02/08/ftp-server-on-esp8266-and-esp32  

## Installation

```sh
idf.py add-dependency "Cezap/simple_ftp_server^1.0.1"
```

Or in `main/idf_component.yml`:

```yaml
dependencies:
  Cezap/simple_ftp_server: "^1.0.1"
```

In code: `#include "simple_ftp_server.h"`

## Quick start

First WiFi + mount FS (example — SPIFFS), then FTP:

```c
#include "simple_ftp_server.h"

void app_main(void)
{
    /* ... wifi_init_sta(); esp_vfs_spiffs_register(...); ... */

    simple_ftp_config_t cfg = SIMPLE_FTP_CONFIG_DEFAULT();
    cfg.user = "user";
    cfg.pass = "password";
    cfg.base_path = "/spiffs";   /* FTP "/" = this path in VFS */

    simple_ftp_handle_t ftp;
    ESP_ERROR_CHECK(simple_ftp_create(&cfg, &ftp));
    ESP_ERROR_CHECK(simple_ftp_start(ftp));
}
```

Connecting from a PC (FileZilla / WinSCP):

- Host = board IP, port **21**
- Username/password as in `cfg`
- Mode: **Passive** (PASV), default data port **50009**

If PASV returns the wrong IP (NAT / AP) — set it manually:

```c
simple_ftp_set_local_ip(ftp, /* host-order */ 0xC0A8010A); /* 192.168.1.10 */
```

## Arduino API Mapping

| Arduino SimpleFTPServer | ESP-IDF |
|-------------------------|---------|
| `FtpServer ftp;` | `simple_ftp_create()` |
| `ftp.begin(user, pass)` | `simple_ftp_start()` |
| `ftp.handleFTP()` in `loop` | task inside the component |
| `ftp.end()` | `simple_ftp_stop()` |
| `setCallback` / `setTransferCallback` | `cfg.event_cb` / `cfg.xfer_cb` |
| `SD` / `LittleFS` / `SPIFFS` | VFS `base_path` |

## FTP Commands

USER, PASS, CWD, CDUP, PWD, QUIT, NOOP, MODE, PASV, PORT, STRU, TYPE,  
ABOR, DELE, LIST, NLST, MLSD, MLST, RETR, STOR, APPE, MKD, RMD,  
RNFR, RNTO, MDTM, SIZE, FEAT, SITE FREE, REST, SYST, HELP.

## Example

```sh
cd examples/default
idf.py set-target esp32
idf.py menuconfig   # WiFi SSID / password
idf.py build
idf.py -p COMx flash monitor
```

## License

MIT. Based on SimpleFTPServer © Renzo Mischianti (www.mischianti.org).