# Points at the component sources in the repository root.
get_filename_component(SIMPLE_FTP_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

idf_component_register(
    SRCS "${SIMPLE_FTP_ROOT}/simple_ftp_server.c"
    INCLUDE_DIRS "${SIMPLE_FTP_ROOT}"
    REQUIRES esp_netif lwip freertos
)
