idf_component_register(
    SRCS
        "src/Hasp.cpp"
        "src/HaspBacklight.cpp"
        "src/HaspEvents.cpp"
        "src/HaspFonts.cpp"
        "src/HaspIdle.cpp"
        "src/HaspObjects.cpp"
        "src/HaspPages.cpp"
        "src/HaspStyles.cpp"
        "src/HaspParser.cpp"
    INCLUDE_DIRS "include"
    # Public headers (hasp.hpp et al) expose lvgl.h and ArduinoJson types,
    # so these must be REQUIRES (public) and not PRIV_REQUIRES.
    REQUIRES
        bblanchon__arduinojson
        lvgl__lvgl
        espressif__esp_lvgl_adapter
        espressif__esp_board_manager  # HaspBacklight
    PRIV_REQUIRES
        esp_timer
        heap
        log
        freertos
        esp_board_manager
)