cmake_minimum_required(VERSION 3.16)

foreach(var BSP_VENDOR BSP_BOARD BSP_AMEND)
    if(DEFINED ${var} AND NOT "${${var}}" STREQUAL "")
        set(ENV{${var}} "${${var}}")
    endif()
endforeach()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Name bin file from CMAKE_BINARY_DIR
get_filename_component(PRESET_NAME "${CMAKE_BINARY_DIR}" NAME)

if(NOT "${PRESET_NAME}" STREQUAL "" AND NOT "${PRESET_NAME}" STREQUAL "build")
    project(openhasp_${PRESET_NAME})
else()
    project(openhasp)
endif()

# Find the FreeType component
if(TARGET __idf_espressif__freetype)
    set(ft_target __idf_espressif__freetype)
elseif(TARGET espressif__freetype)
    set(ft_target espressif__freetype)
endif()

# Link FreeType with our ft_override interface
if(DEFINED ft_target)
    get_target_property(ft_type ${ft_target} TYPE)
    if(ft_type STREQUAL "INTERFACE_LIBRARY")
        target_include_directories(${ft_target} BEFORE INTERFACE
            "${CMAKE_CURRENT_SOURCE_DIR}/components/ft_override/include"
        )
    else()
        target_include_directories(${ft_target} BEFORE PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/components/ft_override/include"
        )
    endif()

    if(TARGET __idf_ft_override)
        target_link_libraries(${ft_target} INTERFACE __idf_ft_override)
    endif()
endif()

# Link FreeType with the LVGL component
if(TARGET __idf_lvgl__lvgl AND DEFINED ft_target)
    target_link_libraries(__idf_lvgl__lvgl PUBLIC ${ft_target})
endif()

# Link PPA driver headers to LVGL for P4 and S31
idf_build_get_property(target IDF_TARGET)
if(${target} STREQUAL "esp32p4" OR ${target} STREQUAL "esp32s31")
    idf_component_get_property(lvgl_lib lvgl__lvgl COMPONENT_LIB)
    if(TARGET idf::esp_driver_ppa)
        target_link_libraries(${lvgl_lib} PUBLIC idf::esp_driver_ppa)
    endif()
endif()


# Expose joltwallet__littlefs headers to espressif__esp_board_manager (needed for dev_littlefs_sub_flash.c)
if(TARGET __idf_espressif__esp_board_manager AND TARGET __idf_joltwallet__littlefs)
    target_link_libraries(__idf_espressif__esp_board_manager PRIVATE __idf_joltwallet__littlefs)
endif()
