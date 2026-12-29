idf_component_register(
    SRCS "src/ota_svc.c"
    INCLUDE_DIRS "include"
    REQUIRES app_update esp_app_format esp_partition log
)