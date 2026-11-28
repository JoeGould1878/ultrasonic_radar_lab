# hcsr04_calc.c is pure C (no ESP-IDF code): also built on the laptop by host_tests/ (esp_err.h stubbed there)
idf_component_register(
    SRCS "hcsr04.c" "hcsr04_calc.c"
    INCLUDE_DIRS "include"
    REQUIRES scan_map
    PRIV_REQUIRES esp_driver_gpio esp_timer esp_rom freertos log
)
