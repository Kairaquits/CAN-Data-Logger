idf_component_register(SRCS "main.c" "can_logger.c"
                       PRIV_REQUIRES spi_flash
                       INCLUDE_DIRS "."
                       REQUIRES driver fatfs sdmmc)
