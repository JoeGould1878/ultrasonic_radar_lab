# joystick_calc.c is pure C (no ESP-IDF code): also built on the laptop by host_tests/ (esp_err.h stubbed there)
idf_component_register(
    SRCS "joystick.c" "joystick_calc.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES esp_adc log
)
