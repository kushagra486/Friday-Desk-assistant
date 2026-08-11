#include "board.h"

#include "application.h"
#include "config.h"
#include "display/oled_display.h"
#include "friday_bluetooth.h"
#include "mcp_server.h"

#include <esp_lcd_panel_ssd1306.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_log.h>
#include <wifi_manager.h>

#include <cstdio>

#define TAG "FridayBoard"

namespace {

const char* DeviceStateToText(DeviceState state) {
    switch (state) {
        case kDeviceStateStarting:
            return "BOOT";
        case kDeviceStateWifiConfiguring:
            return "WIFI-CFG";
        case kDeviceStateIdle:
            return "IDLE";
        case kDeviceStateConnecting:
            return "CONNECT";
        case kDeviceStateListening:
            return "LISTEN";
        case kDeviceStateSpeaking:
            return "SPEAK";
        case kDeviceStateUpgrading:
            return "UPGRADE";
        case kDeviceStateActivating:
            return "ACTIVATE";
        case kDeviceStateAudioTesting:
            return "AUDIO-TEST";
        case kDeviceStateFatalError:
            return "ERROR";
        default:
            return "UNKNOWN";
    }
}

}  // namespace

FridayBoard::FridayBoard() : boot_button_(BOOT_BUTTON_GPIO) {
    InitializeFaceI2c();
    InitializeFaceDisplay();
    InitializeStatusI2c();
    InitializeStatusDisplay();
    InitializeAudioCodec();
    InitializeButtons();
    InitializeTools();
    InitializeStatusTimer();
}

void FridayBoard::InitializeFaceI2c() {
    i2c_master_bus_config_t bus_config = {
        .i2c_port = (i2c_port_t)0,
        .sda_io_num = DISPLAY_SDA_PIN,
        .scl_io_num = DISPLAY_SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .intr_priority = 0,
        .trans_queue_depth = 0,
        .flags = {.enable_internal_pullup = 1},
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &face_i2c_bus_));
}

void FridayBoard::InitializeStatusI2c() {
    i2c_master_bus_config_t bus_config = {
        .i2c_port = (i2c_port_t)1,
        .sda_io_num = STATUS_DISPLAY_SDA_PIN,
        .scl_io_num = STATUS_DISPLAY_SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .intr_priority = 0,
        .trans_queue_depth = 0,
        .flags = {.enable_internal_pullup = 1},
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &status_i2c_bus_));
}

void FridayBoard::InitializeFaceDisplay() {
    esp_lcd_panel_io_i2c_config_t io_config = {
        .dev_addr = SSD1306_I2C_ADDR,
        .scl_speed_hz = 400 * 1000,
        .control_phase_bytes = 1,
        .dc_bit_offset = 6,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .on_color_trans_done = nullptr,
        .user_ctx = nullptr,
        .flags = {.dc_low_on_data = 0, .disable_control_phase = 0},
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(face_i2c_bus_, &io_config, &face_panel_io_));

    esp_lcd_panel_dev_config_t panel_config = {};
    panel_config.reset_gpio_num = GPIO_NUM_NC;
    panel_config.bits_per_pixel = 1;
    esp_lcd_panel_ssd1306_config_t ssd1306_config = {.height = static_cast<uint8_t>(DISPLAY_HEIGHT)};
    panel_config.vendor_config = &ssd1306_config;
    ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(face_panel_io_, &panel_config, &face_panel_));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(face_panel_));
    if (esp_lcd_panel_init(face_panel_) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize FRIDAY face display");
        display_ = new NoDisplay();
        return;
    }
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(face_panel_, true));

    display_ = new OledDisplay(face_panel_io_, face_panel_, DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_MIRROR_X,
                                DISPLAY_MIRROR_Y);
}

void FridayBoard::InitializeStatusDisplay() {
    esp_lcd_panel_io_i2c_config_t io_config = {
        .dev_addr = SSD1306_I2C_ADDR,
        .scl_speed_hz = 400 * 1000,
        .control_phase_bytes = 1,
        .dc_bit_offset = 6,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .on_color_trans_done = nullptr,
        .user_ctx = nullptr,
        .flags = {.dc_low_on_data = 0, .disable_control_phase = 0},
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(status_i2c_bus_, &io_config, &status_panel_io_));

    esp_lcd_panel_dev_config_t panel_config = {};
    panel_config.reset_gpio_num = GPIO_NUM_NC;
    panel_config.bits_per_pixel = 1;
    esp_lcd_panel_ssd1306_config_t ssd1306_config = {.height = static_cast<uint8_t>(STATUS_DISPLAY_HEIGHT)};
    panel_config.vendor_config = &ssd1306_config;
    ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(status_panel_io_, &panel_config, &status_panel_));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(status_panel_));
    if (esp_lcd_panel_init(status_panel_) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize status display");
        return;
    }
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(status_panel_, true));

    status_display_ = new FridayStatusDisplay(status_panel_io_, status_panel_, STATUS_DISPLAY_WIDTH,
                                               STATUS_DISPLAY_HEIGHT);
}

void FridayBoard::InitializeAudioCodec() {
    static FridayAudioCodec audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE, AUDIO_I2S_SPK_GPIO_BCLK,
                                         AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT, AUDIO_I2S_MIC_GPIO_SCK,
                                         AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
    audio_codec_ = &audio_codec;
}

void FridayBoard::InitializeButtons() {
    boot_button_.OnClick([this]() {
        auto& app = Application::GetInstance();
        if (app.GetDeviceState() == kDeviceStateStarting) {
            EnterWifiConfigMode();
            return;
        }
        app.ToggleChatState();
    });

    boot_button_.OnLongPress([this]() { Application::GetInstance().WakeWordInvoke("FRIDAY"); });
}

void FridayBoard::InitializeTools() {
    auto& mcp_server = McpServer::GetInstance();

    // self.get_device_status and self.audio_speaker.set_volume are already
    // registered generically by McpServer for every board; FRIDAY only adds
    // the hardware-specific tools below.

    mcp_server.AddTool("self.friday.get_audio_output",
        "Returns which speaker output FRIDAY is currently using: \"wired\" (MAX98357A) or \"bluetooth\" (Z-BEAT).",
        PropertyList(), [this](const PropertyList&) -> ReturnValue { return GetAudioOutputName(); });

    mcp_server.AddTool("self.friday.set_bluetooth",
        "Turns Bluetooth A2DP output to the Z-BEAT speaker on or off. When turned on, FRIDAY looks for and "
        "connects to Z-BEAT and the wired speaker output is disabled while connected. When turned off, FRIDAY "
        "falls back to the wired MAX98357A speaker.",
        PropertyList({Property("enabled", kPropertyTypeBoolean)}), [](const PropertyList& properties) -> ReturnValue {
            bool enabled = properties["enabled"].value<bool>();
            auto& bt = FridayBluetoothOutput::GetInstance();
            if (enabled) {
                if (!bt.Enable("Z-BEAT")) {
                    return std::string(
                        "Bluetooth Classic/A2DP support was not compiled into this build. See "
                        "main/boards/friday-esp32-devkit-v1/README.md.");
                }
            } else {
                bt.Disable();
            }
            return true;
        });

    mcp_server.AddTool("self.friday.set_amp",
        "Enables or disables the wired MAX98357A amplifier output, independent of the Bluetooth switch.",
        PropertyList({Property("enabled", kPropertyTypeBoolean)}), [this](const PropertyList& properties) -> ReturnValue {
            audio_codec_->SetWiredAmpEnabled(properties["enabled"].value<bool>());
            return true;
        });

    mcp_server.AddTool("self.friday.get_wifi_status",
        "Returns FRIDAY's current Wi-Fi SSID and signal strength (RSSI in dBm).", PropertyList(),
        [](const PropertyList&) -> ReturnValue {
            auto& wifi = WifiManager::GetInstance();
            if (!wifi.IsConnected()) {
                return std::string("disconnected");
            }
            char buf[96];
            snprintf(buf, sizeof(buf), "ssid=%s rssi=%ddBm", wifi.GetSsid().c_str(), wifi.GetRssi());
            return std::string(buf);
        });

    mcp_server.AddTool("self.friday.set_display_mode",
        "Controls the OLED #2 system status panel. mode=\"status\" shows Wi-Fi/AI/MCP/mic/audio/BT/state, "
        "mode=\"off\" blanks it.",
        PropertyList({Property("mode", kPropertyTypeString)}), [this](const PropertyList& properties) -> ReturnValue {
            const std::string& mode = properties["mode"].value<std::string>();
            if (status_panel_ != nullptr) {
                esp_lcd_panel_disp_on_off(status_panel_, mode != "off");
            }
            return true;
        });

    mcp_server.AddTool("self.friday.set_friday_emotion",
        "Sets the FRIDAY face expression shown on OLED #1, e.g. \"happy\", \"sad\", \"angry\", \"neutral\", "
        "\"sleepy\", \"thinking\".",
        PropertyList({Property("emotion", kPropertyTypeString)}), [this](const PropertyList& properties) -> ReturnValue {
            display_->SetEmotion(properties["emotion"].value<std::string>().c_str());
            return true;
        });
}

void FridayBoard::InitializeStatusTimer() {
    esp_timer_create_args_t timer_args = {
        .callback =
            [](void* arg) { static_cast<FridayBoard*>(arg)->RefreshStatusDisplay(); },
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "friday_status",
        .skip_unhandled_events = true,
    };
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &status_timer_));
    ESP_ERROR_CHECK(esp_timer_start_periodic(status_timer_, 2 * 1000 * 1000));
    RefreshStatusDisplay();
}

std::string FridayBoard::GetAudioOutputName() const {
    auto& bt = FridayBluetoothOutput::GetInstance();
    if (bt.IsEnabled() && bt.IsConnected()) {
        return "bluetooth";
    }
    return "wired";
}

void FridayBoard::RefreshStatusDisplay() {
    if (status_display_ == nullptr) {
        return;
    }

    auto& wifi = WifiManager::GetInstance();
    bool wifi_ok = wifi.IsConnected();
    std::string rssi_text = wifi_ok ? (std::to_string(wifi.GetRssi()) + "dBm") : "--";

    auto& bt = FridayBluetoothOutput::GetInstance();
    std::string bt_text = !bt.IsSupported() ? "N/A" : (bt.IsConnected() ? "ON" : (bt.IsEnabled() ? ".." : "OFF"));

    std::string audio_text = GetAudioOutputName() == "bluetooth" ? "BT" : (audio_codec_->IsWiredAmpEnabled() ? "AMP" : "MUTE");

    auto state = Application::GetInstance().GetDeviceState();

    status_display_->SetStatus(wifi_ok ? "OK" : "--", "OK", "OK", "OK", audio_text, bt_text,
                                DeviceStateToText(state), rssi_text);
}

AudioCodec* FridayBoard::GetAudioCodec() { return audio_codec_; }

Display* FridayBoard::GetDisplay() { return display_; }

DECLARE_BOARD(FridayBoard);
