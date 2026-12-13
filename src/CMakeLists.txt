idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES sensors sht31 monitoring wifi_manager esp_timer
)