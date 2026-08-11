#ifndef _FRIDAY_STATUS_DISPLAY_H_
#define _FRIDAY_STATUS_DISPLAY_H_

#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <lvgl.h>

#include <string>

// Independent SSD1306 status panel (OLED #2).
//
// This is intentionally NOT a subclass of Display / LvglDisplay: only one
// Display can be registered with the application (it drives the FRIDAY
// face on OLED #1). This class owns a second lv_display_t on the same
// LVGL port and renders a simple multi-line status readout instead of the
// chat UI, so it can be updated independently of the assistant state.
class FridayStatusDisplay {
public:
    FridayStatusDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width, int height);
    ~FridayStatusDisplay();

    // Replaces the full status block in one shot.
    void SetStatus(const std::string& wifi, const std::string& ai, const std::string& mcp, const std::string& mic,
                    const std::string& audio_output, const std::string& bluetooth, const std::string& state,
                    const std::string& rssi);

private:
    esp_lcd_panel_io_handle_t panel_io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;
    lv_display_t* display_ = nullptr;
    lv_obj_t* body_label_ = nullptr;

    void SetupUi(int width, int height);
};

#endif  // _FRIDAY_STATUS_DISPLAY_H_
