if(NOT IDF_TARGET STREQUAL "esp32s3")
    message(FATAL_ERROR "TICKEY SDK supports ESP32-S3 only")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/third_party/freetype/sources.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/storage.cmake")
set(_lgfx_root "${CMAKE_CURRENT_LIST_DIR}/third_party/lgfx")
if(NOT EXISTS "${_lgfx_root}/src/LovyanGFX.hpp")
    message(FATAL_ERROR "Missing TICKEY graphics sources in third_party/lgfx.")
endif()
file(GLOB _lgfx_sources
    "${_lgfx_root}/src/lgfx/utility/*.c" "${_lgfx_root}/src/lgfx/v1/*.cpp"
    "${_lgfx_root}/src/lgfx/v1/misc/*.cpp" "${_lgfx_root}/src/lgfx/v1/panel/*.cpp"
    "${_lgfx_root}/src/lgfx/v1/lv_font/*.c"
    "${_lgfx_root}/src/lgfx/Fonts/efont/*.c"
    "${_lgfx_root}/src/lgfx/Fonts/IPA/*.c"
    "${_lgfx_root}/src/lgfx/Fonts/lvgl/*.c"
    "${_lgfx_root}/src/lgfx/v1/platforms/esp32/*.cpp"
    "${_lgfx_root}/src/lgfx/v1/platforms/esp32s3/*.cpp"
    "${_lgfx_root}/src/lgfx/v1/platforms/arduino_default/*.cpp")
set(_tickey_sources
    "src/Tickey.cpp"
    "src/Buttons.cpp"
    "src/FaultState.cpp"
    "src/Screen.cpp"
    "src/gfx/lovyangfx_ttf_font.cpp"
    "src/ui/SpectraPalette.cpp"
    "src/nfc/Nfc.cpp"
    "src/nfc/St25DvDriver.cpp"
    "src/nfc/NdefUriBuilder.cpp"
    "src/power/Power.cpp"
    "src/power/Aw32001Charger.cpp"
    "src/power/Aw32001RegisterPolicy.cpp"
    "src/power/Battery.cpp"
    "src/storage/ExternalFlash.cpp"
    "src/storage/NandBackend.cpp")
idf_component_register(
    SRCS ${_tickey_sources} ${TICKEY_STORAGE_SOURCES} ${_lgfx_sources} ${TICKET_FREETYPE_SOURCES}
    INCLUDE_DIRS "src" "src/gfx" "${_lgfx_root}/src"
    PRIV_INCLUDE_DIRS ${TICKET_FREETYPE_INCLUDE_DIRS} "third_party/spi_nand_flash/include" "third_party/spi_nand_flash/priv_include" "third_party/dhara"
    REQUIRES ${TICKEY_STORAGE_REQUIRES} nvs_flash efuse esp_lcd driver esp_mm hal esp_driver_ledc esp_driver_i2s esp_adc
    esp_driver_gpio esp_driver_i2c esp_driver_spi esp_timer esp_hw_support esp_psram)
target_compile_definitions(${COMPONENT_LIB} PRIVATE ${TICKET_FREETYPE_COMPILE_DEFINITIONS})
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
if(NOT TICKEY_PANEL_SOURCE_BUILD)
    if(NOT CONFIG_FREERTOS_HZ EQUAL 1000 OR NOT CONFIG_SPIRAM)
        message(FATAL_ERROR "TICKEY binary requires CONFIG_FREERTOS_HZ=1000 and CONFIG_SPIRAM=y")
    endif()
    set(_archive "${CMAKE_CURRENT_LIST_DIR}/lib/esp32s3/idf-${IDF_VERSION_MAJOR}.${IDF_VERSION_MINOR}/libtickey_panel.a")
    if(NOT EXISTS "${_archive}")
        message(FATAL_ERROR "Missing compatible TICKEY panel binary: ${_archive}. Install a release matching your IDF version.")
    endif()
    add_prebuilt_library(tickey_panel_binary "${_archive}" REQUIRES esp_driver_gpio esp_driver_spi esp_timer esp_hw_support)
    target_link_libraries(${COMPONENT_LIB} PUBLIC tickey_panel_binary)
endif()
# Make the upstream loader instantiate the optimized FreeType adapter.
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/third_party/lgfx/src/lgfx/v1/LGFXBase.cpp"
    PROPERTIES COMPILE_OPTIONS "-include;${CMAKE_CURRENT_LIST_DIR}/src/gfx/lovyangfx_ttf_font.hpp")
