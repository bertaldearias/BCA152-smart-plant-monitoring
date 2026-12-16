idf_component_register(
    SRCS "telegram.c"
         "discord.c"
         "ntfy.c"
         "gmail.c"
         "notify_policy.c"
         "notify_message.c"
         "notifier.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_http_client monitoring
    PRIV_REQUIRES esp-tls mbedtls esp_timer wifi_manager
)