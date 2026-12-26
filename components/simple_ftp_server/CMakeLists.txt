idf_component_register(
    SRCS simple_ftp_server.c
    INCLUDE_DIRS .
    REQUIRES esp_netif lwip freertos
)
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wall
    -Wextra
    -Werror
    -Wno-error=missing-field-initializers
    -Wno-error=stringop-truncation
)

idf_build_set_property(
    COMPILE_OPTIONS
    "-Wall;-Wextra;-Werror;-Wno-error=missing-field-initializers;-Wno-error=stringop-truncation"
    APPEND
)