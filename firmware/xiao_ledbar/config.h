#pragma once

// D0 on Seeed XIAO ESP32-C6.
constexpr uint8_t STRIP_PIN = 0;
// Built-in yellow LED is active-low; GPIO9 is the BOOT button.
constexpr uint8_t IDENTIFY_PIN = 15;
constexpr bool IDENTIFY_ACTIVE_LOW = true;
constexpr uint8_t RESET_BUTTON_PIN = 9;
constexpr uint8_t LIGHT_ENDPOINT = 1;
constexpr uint8_t ANTENNA_ENABLE_PIN = 3;
constexpr uint8_t ANTENNA_SELECT_PIN = 14;
constexpr uint16_t SETTINGS_CLUSTER = 0xFC00;
constexpr uint16_t ANTENNA_ATTRIBUTE = 0x0000;

// PWM output for a single-colour strip driven through a MOSFET.
constexpr uint32_t PWM_FREQUENCY = 5000;
constexpr uint8_t PWM_RESOLUTION = 12;
