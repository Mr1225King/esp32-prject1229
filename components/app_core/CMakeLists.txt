# 纯 C 应用状态机：不依赖 ESP-IDF，可在主机端直接编译测试
idf_component_register(
    SRCS "src/app_core.c"
    INCLUDE_DIRS "include"
)