/**
 * @file esp_err.h
 * @brief Laptop stand-in for ESP-IDF's esp_err.h, only so the driver headers
 *        (hcsr04.h, servo.h, joystick.h) can be included by the host tests of
 *        their pure *_calc.c files. Not used by the firmware build (IDF has
 *        its own). Written by Claude (Anthropic) for Joe Gould.
 */
#pragma once
typedef int esp_err_t;
#define ESP_OK   0
#define ESP_FAIL (-1)
