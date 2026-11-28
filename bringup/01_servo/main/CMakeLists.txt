idf_component_register(
    SRCS "servo_main.c"
    INCLUDE_DIRS "." "../../../main" "../../common"
    PRIV_REQUIRES servo esp_driver_gpio esp_system esp_timer
)
