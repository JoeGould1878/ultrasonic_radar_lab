idf_component_register(
    SRCS
        "main.c"
        "scan_task.c"
        "input_task.c"
        "serial_out.c"
        "scan_calc.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        hcsr04 servo joystick button
        scan_map sweep_plan target_track mode_fsm lock_loop proto_fmt
        esp_timer freertos log esp_rom
)
