idf_component_register(
    SRCS "src/drv_led.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_gpio bsp soc
)