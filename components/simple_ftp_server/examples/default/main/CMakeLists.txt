idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES simple_ftp_server nvs_flash esp_wifi esp_event esp_netif spiffs
)
