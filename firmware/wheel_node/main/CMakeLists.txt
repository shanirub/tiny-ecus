idf_component_register(SRCS "main.c" "commands.c" "drive.c" "encoder.c" "telemetry.c"
                       PRIV_REQUIRES tiny_common tiny_cmd tiny_console tiny_motor tiny_pi tiny_qdec tiny_speed esp_driver_gpio esp_driver_ledc
                                     esp_timer esp_app_format)
