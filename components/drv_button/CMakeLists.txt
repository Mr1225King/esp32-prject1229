idf_component_register(
    SRCS "src/drv_button.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_gpio soc
)