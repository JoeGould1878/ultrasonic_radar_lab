idf_component_register(
    SRCS "hcsr04_main.c"
    INCLUDE_DIRS "." "../../../main" "../../common"
    PRIV_REQUIRES hcsr04 scan_map esp_system esp_timer
)
