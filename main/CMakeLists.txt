idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES app_core bsp drv_led drv_button audio ota_svc
)