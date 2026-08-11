#include "status_display.h"

#include <esp_log.h>
#include <esp_lvgl_port.h>

#define TAG "FridayStatusDisplay"

// Same built-in font every other small-OLED board already links in via
// BUILTIN_TEXT_FONT (see main/CMakeLists.txt), so no extra font asset is needed.
LV_FONT_DECLARE(BUILTIN_TEXT_FONT);

FridayStatusDisplay::FridayStatusDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
                                          int height)
    : panel_io_(panel_io), panel_(panel) {
    // NOTE: lvgl_port_init() is expected to have already been called once by
    // OLED #1 (the FRIDAY face). This just registers a second display on the
    // same LVGL port/task, which esp_lvgl_port supports natively.
    const lvgl_port_display_cfg_t display_cfg = {
        .io_handle = panel_io_,
        .panel_handle = panel_,
        .control_handle = nullptr,
        .buffer_size = static_cast<uint32_t>(width * height),
        .double_buffer = false,
        .trans_size = 0,
        .hres = static_cast<uint32_t>(width),
        .vres = static_cast<uint32_t>(height),
        .monochrome = true,
        .rotation =
            {
                .swap_xy = false,
                .mirror_x = false,
                .mirror_y = false,
            },
        .flags =
            {
                .buff_dma = 1,
                .buff_spiram = 0,
                .sw_rotate = 0,
                .full_refresh = 0,
                .direct_mode = 0,
            },
    };

    display_ = lvgl_port_add_disp(&display_cfg);
    if (display_ == nullptr) {
        ESP_LOGE(TAG, "Failed to add status display");
        return;
    }

    SetupUi(width, height);
}

FridayStatusDisplay::~FridayStatusDisplay() {
    if (panel_ != nullptr) {
        esp_lcd_panel_del(panel_);
    }
    if (panel_io_ != nullptr) {
        esp_lcd_panel_io_del(panel_io_);
    }
}

void FridayStatusDisplay::SetupUi(int width, int height) {
    if (display_ == nullptr) {
        return;
    }

    lvgl_port_lock(0);

    lv_obj_t* screen = lv_display_get_screen_active(display_);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);

    body_label_ = lv_label_create(screen);
    lv_obj_set_style_text_font(body_label_, &BUILTIN_TEXT_FONT, 0);
    lv_obj_set_style_text_color(body_label_, lv_color_white(), 0);
    lv_obj_set_style_text_line_space(body_label_, -2, 0);
    lv_label_set_long_mode(body_label_, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(body_label_, width);
    lv_obj_set_pos(body_label_, 0, 0);
    lv_label_set_text(body_label_, "FRIDAY\nBOOTING...");

    lvgl_port_unlock();
}

void FridayStatusDisplay::SetStatus(const std::string& wifi, const std::string& ai, const std::string& mcp,
                                     const std::string& mic, const std::string& audio_output,
                                     const std::string& bluetooth, const std::string& state,
                                     const std::string& rssi) {
    if (body_label_ == nullptr) {
        return;
    }

    std::string text = "FRIDAY  " + state + "\n" + "WIFI:" + wifi + " " + rssi + "\n" + "AI:" + ai + " MCP:" + mcp +
                        " MIC:" + mic + "\n" + "AUD:" + audio_output + " BT:" + bluetooth;

    lvgl_port_lock(0);
    lv_label_set_text(body_label_, text.c_str());
    lvgl_port_unlock();
}
