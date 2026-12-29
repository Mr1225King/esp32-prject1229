idf_component_register(
    SRCS "src/audio_i2s.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_i2s bsp
)