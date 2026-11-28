# button_calc.c is pure C (no ESP-IDF code): also built on the laptop by host_tests/ (esp_err.h stubbed there)
idf_component_register(
    SRCS "button.c" "button_calc.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES esp_driver_gpio
)
