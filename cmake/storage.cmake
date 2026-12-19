set(_nand "${CMAKE_CURRENT_LIST_DIR}/../third_party/spi_nand_flash")
set(TICKEY_STORAGE_SOURCES
    "${_nand}/src/nand.c"
    "${_nand}/src/dhara_glue.c"
    "${_nand}/src/nand_impl_wrap.c"
    "${_nand}/src/nand_impl.c"
    "${_nand}/src/nand_diag_api.c"
    "${_nand}/src/spi_nand_flash_test_helpers.c"
    "${_nand}/src/spi_nand_oper.c"
    "${_nand}/src/devices/nand_winbond.c"
    "${_nand}/src/devices/nand_gigadevice.c"
    "${_nand}/src/devices/nand_alliance.c"
    "${_nand}/src/devices/nand_micron.c"
    "${_nand}/src/devices/nand_zetta.c"
    "${_nand}/src/devices/nand_xtx.c"
)
file(GLOB _dhara "${CMAKE_CURRENT_LIST_DIR}/../third_party/dhara/dhara/*.c")
list(APPEND TICKEY_STORAGE_SOURCES ${_dhara})
set(TICKEY_STORAGE_REQUIRES fatfs)
if(IDF_VERSION_MAJOR GREATER_EQUAL 6)
    list(APPEND TICKEY_STORAGE_REQUIRES esp_blockdev)
    if(CONFIG_NAND_FLASH_ENABLE_BDL)
        list(APPEND TICKEY_STORAGE_SOURCES "${_nand}/src/nand_flash_blockdev.c" "${_nand}/src/nand_wl_blockdev.c")
    endif()
endif()
