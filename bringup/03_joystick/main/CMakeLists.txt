idf_component_register(
    SRCS "joystick_main.c"
    INCLUDE_DIRS "." "../../../main" "../../common"
    PRIV_REQUIRES joystick button esp_driver_gpio esp_system esp_timer
)
