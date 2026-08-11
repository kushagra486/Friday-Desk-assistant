#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

// FRIDAY - classic ESP32-WROOM-32 / ESP32 DevKit V1
//
// This GPIO map matches an already wired and tested breadboard build.
// Do not change these values unless the physical wiring changes too.

#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

// INMP441 I2S microphone and MAX98357A I2S amplifier are two independent
// I2S peripherals on the classic ESP32 (I2S0 for speaker TX, I2S1 for mic RX),
// so simplex mode is used.
#define AUDIO_I2S_METHOD_SIMPLEX

// INMP441 microphone
#define AUDIO_I2S_MIC_GPIO_SCK  GPIO_NUM_26  // BCLK
#define AUDIO_I2S_MIC_GPIO_WS   GPIO_NUM_25  // LRCLK / WS
#define AUDIO_I2S_MIC_GPIO_DIN  GPIO_NUM_33  // SD / DATA (L/R pin tied to GND on the module)

// MAX98357A amplifier -> wired speaker
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_14
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_15
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_22

#define BOOT_BUTTON_GPIO GPIO_NUM_0

// OLED #1 - FRIDAY face (expressions, emotions, listening/thinking/speaking animation)
#define DISPLAY_SDA_PIN  GPIO_NUM_21
#define DISPLAY_SCL_PIN  GPIO_NUM_19
#define DISPLAY_WIDTH    128
#define DISPLAY_HEIGHT   64
#define DISPLAY_MIRROR_X true
#define DISPLAY_MIRROR_Y true

// OLED #2 - independent system status panel (Wi-Fi, AI, MCP, mic, audio route, BT, state, RSSI)
#define STATUS_DISPLAY_SDA_PIN GPIO_NUM_27
#define STATUS_DISPLAY_SCL_PIN GPIO_NUM_32
#define STATUS_DISPLAY_WIDTH   128
#define STATUS_DISPLAY_HEIGHT  64

#define SSD1306_I2C_ADDR 0x3C

#endif  // _BOARD_CONFIG_H_
