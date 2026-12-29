idf_component_register(SRC_DIRS "." "lua" INCLUDE_DIRS . PRIV_REQUIRES esp_driver_i2c esp_driver_gpio esp_driver_spi esp_timer fatfs sdmmc esp_driver_sdspi esp_driver_i2s)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
