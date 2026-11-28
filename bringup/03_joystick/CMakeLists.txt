# Bring-up project: 03_joystick. Reuses the real driver components of the main firmware.
# Build:  idf.py set-target esp32s3   (once)   then   idf.py build flash monitor
cmake_minimum_required(VERSION 3.16)

# Same defaults as the main firmware (1 kHz tick, 240 MHz, console, 8 MB flash)
set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/../../sdkconfig.defaults")
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../components")
set(COMPONENTS main)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(bringup_03_joystick)
