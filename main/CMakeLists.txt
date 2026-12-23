option(RUN_TESTS "Build the logger test program" OFF)

if(RUN_TESTS)
    set(APP_SOURCE "../tests/test_logger.c")
else()
    set(APP_SOURCE "main.c")
endif()

idf_component_register(SRCS "${APP_SOURCE}" "can_logger.c"
                       PRIV_REQUIRES spi_flash
                       INCLUDE_DIRS "."
                       REQUIRES driver fatfs sdmmc)