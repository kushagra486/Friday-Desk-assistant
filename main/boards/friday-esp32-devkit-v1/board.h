#ifndef _FRIDAY_BOARD_H_
#define _FRIDAY_BOARD_H_

#include "friday_audio_codec.h"
#include "status_display.h"
#include "wifi_board.h"

#include "button.h"

#include <driver/i2c_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_timer.h>

class Display;

class FridayBoard : public WifiBoard {
public:
    FridayBoard();

    AudioCodec* GetAudioCodec() override;
    Display* GetDisplay() override;

private:
    Button boot_button_;

    // OLED #1 - FRIDAY face, driven by the standard Display/Application flow.
    i2c_master_bus_handle_t face_i2c_bus_ = nullptr;
    esp_lcd_panel_io_handle_t face_panel_io_ = nullptr;
    esp_lcd_panel_handle_t face_panel_ = nullptr;
    Display* display_ = nullptr;

    // OLED #2 - independent system status panel.
    i2c_master_bus_handle_t status_i2c_bus_ = nullptr;
    esp_lcd_panel_io_handle_t status_panel_io_ = nullptr;
    esp_lcd_panel_handle_t status_panel_ = nullptr;
    FridayStatusDisplay* status_display_ = nullptr;
    esp_timer_handle_t status_timer_ = nullptr;

    FridayAudioCodec* audio_codec_ = nullptr;

    void InitializeFaceI2c();
    void InitializeFaceDisplay();
    void InitializeStatusI2c();
    void InitializeStatusDisplay();
    void InitializeStatusTimer();
    void InitializeButtons();
    void InitializeAudioCodec();
    void InitializeTools();

    void RefreshStatusDisplay();
    std::string GetAudioOutputName() const;
};

#endif  // _FRIDAY_BOARD_H_
