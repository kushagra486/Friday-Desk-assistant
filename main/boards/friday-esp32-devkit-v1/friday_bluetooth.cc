#include "friday_bluetooth.h"

#include "sdkconfig.h"

#if CONFIG_BT_ENABLED && CONFIG_BT_CLASSIC_ENABLED && CONFIG_BT_A2DP_ENABLE

#include <esp_a2dp_api.h>
#include <esp_bt.h>
#include <esp_bt_device.h>
#include <esp_bt_main.h>
#include <esp_gap_bt_api.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/ringbuf.h>

#include <atomic>
#include <cstring>

#define TAG "FridayBluetoothOutput"

namespace {

constexpr int kA2dpSampleRate = 44100;
constexpr int kA2dpChannels = 2;
constexpr size_t kRingBufferBytes = 8192;  // mono 16-bit source samples

std::string g_target_device_name;
std::atomic<bool> g_enabled{false};
std::atomic<bool> g_connected{false};
esp_bd_addr_t g_peer_bda{};
bool g_have_peer_bda = false;
RingbufHandle_t g_ring_buf = nullptr;

// Simple linear-interpolation upsampler: mono AUDIO_OUTPUT_SAMPLE_RATE -> stereo 44.1kHz.
// Kept intentionally small/self-contained; not a substitute for a proper
// resampler, but adequate for voice-assistant TTS/notification playback.
class Resampler {
public:
    explicit Resampler(int input_rate) : ratio_(static_cast<double>(input_rate) / kA2dpSampleRate) {}

    // Pulls exactly `out_samples` stereo frames from the ring buffer into `out`.
    // Missing input is filled with silence.
    void Render(int16_t* out, int out_frames) {
        for (int i = 0; i < out_frames; i++) {
            int16_t sample = NextInputSample();
            out[2 * i] = sample;
            out[2 * i + 1] = sample;
        }
    }

private:
    double ratio_;
    double pos_ = 0.0;
    int16_t last_sample_ = 0;

    int16_t NextInputSample() {
        pos_ += ratio_;
        if (pos_ < 1.0) {
            return last_sample_;
        }
        int to_consume = static_cast<int>(pos_);
        pos_ -= to_consume;

        int16_t sample = last_sample_;
        for (int i = 0; i < to_consume; i++) {
            size_t item_size = 0;
            void* item = xRingbufferReceiveUpTo(g_ring_buf, &item_size, 0, sizeof(int16_t));
            if (item == nullptr || item_size < sizeof(int16_t)) {
                sample = 0;  // underrun -> silence, do not stall the A2DP callback
                if (item != nullptr) {
                    vRingbufferReturnItem(g_ring_buf, item);
                }
                break;
            }
            std::memcpy(&sample, item, sizeof(int16_t));
            vRingbufferReturnItem(g_ring_buf, item);
        }
        last_sample_ = sample;
        return sample;
    }
};

Resampler* g_resampler = nullptr;

int32_t BtAppA2dDataCb(uint8_t* data, int32_t len) {
    if (data == nullptr || len <= 0 || g_resampler == nullptr) {
        return 0;
    }
    int frames = len / (kA2dpChannels * sizeof(int16_t));
    g_resampler->Render(reinterpret_cast<int16_t*>(data), frames);
    return frames * kA2dpChannels * sizeof(int16_t);
}

void BtAppGapCb(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t* param) {
    switch (event) {
        case ESP_BT_GAP_DISC_RES_EVT: {
            std::string name;
            for (int i = 0; i < param->disc_res.num_prop; i++) {
                auto& prop = param->disc_res.prop[i];
                if (prop.type == ESP_BT_GAP_DEV_PROP_BDNAME) {
                    name.assign(static_cast<const char*>(prop.val), prop.len);
                }
            }
            if (!name.empty() && name == g_target_device_name) {
                ESP_LOGI(TAG, "Found target speaker '%s', connecting", name.c_str());
                std::memcpy(g_peer_bda, param->disc_res.bda, sizeof(esp_bd_addr_t));
                g_have_peer_bda = true;
                esp_bt_gap_cancel_discovery();
                esp_a2d_source_connect(g_peer_bda);
            }
            break;
        }
        case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
            if (param->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED && !g_connected.load() &&
                g_enabled.load() && !g_have_peer_bda) {
                // Nothing found this pass; keep looking for Z-BEAT while BT output is enabled.
                esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 10, 0);
            }
            break;
        default:
            break;
    }
}

void BtAppA2dCb(esp_a2d_cb_event_t event, esp_a2d_cb_param_t* param) {
    if (event == ESP_A2D_CONNECTION_STATE_EVT) {
        bool connected = param->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED;
        g_connected.store(connected);
        ESP_LOGI(TAG, "A2DP connection state: %d (connected=%d)", param->conn_stat.state, connected);
        if (!connected && g_enabled.load()) {
            g_have_peer_bda = false;
            esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 10, 0);
        }
    }
}

}  // namespace

FridayBluetoothOutput& FridayBluetoothOutput::GetInstance() {
    static FridayBluetoothOutput instance;
    return instance;
}

bool FridayBluetoothOutput::IsSupported() const { return true; }

bool FridayBluetoothOutput::Enable(const std::string& device_name) {
    if (g_enabled.load()) {
        return true;
    }
    g_target_device_name = device_name;

    if (g_ring_buf == nullptr) {
        g_ring_buf = xRingbufferCreate(kRingBufferBytes, RINGBUF_TYPE_BYTEBUF);
    }
    // Matches AUDIO_OUTPUT_SAMPLE_RATE in config.h.
    static Resampler resampler(24000);
    g_resampler = &resampler;

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    if (esp_bt_controller_init(&bt_cfg) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to init BT controller");
        return false;
    }
    if (esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to enable classic BT controller");
        return false;
    }
    if (esp_bluedroid_init() != ESP_OK || esp_bluedroid_enable() != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start bluedroid stack");
        return false;
    }

    esp_bt_gap_register_callback(BtAppGapCb);
    esp_bt_dev_set_device_name("FRIDAY");
    esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);

    esp_a2d_register_callback(BtAppA2dCb);
    esp_a2d_source_register_data_callback(BtAppA2dDataCb);
    esp_a2d_source_init();

    g_enabled.store(true);
    esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 10, 0);
    return true;
}

void FridayBluetoothOutput::Disable() {
    if (!g_enabled.load()) {
        return;
    }
    g_enabled.store(false);
    if (g_connected.load()) {
        esp_a2d_source_disconnect(g_peer_bda);
    }
    esp_bt_gap_cancel_discovery();
    esp_a2d_source_deinit();
    esp_bluedroid_disable();
    esp_bluedroid_deinit();
    esp_bt_controller_disable();
    esp_bt_controller_deinit();
    g_connected.store(false);
    g_have_peer_bda = false;
}

bool FridayBluetoothOutput::IsEnabled() const { return g_enabled.load(); }

bool FridayBluetoothOutput::IsConnected() const { return g_connected.load(); }

void FridayBluetoothOutput::Feed(const int16_t* data, int samples) {
    if (!g_connected.load() || g_ring_buf == nullptr || data == nullptr || samples <= 0) {
        return;
    }
    xRingbufferSend(g_ring_buf, data, samples * sizeof(int16_t), 0);
}

#else  // Bluetooth Classic A2DP source not enabled in menuconfig for this build.

FridayBluetoothOutput& FridayBluetoothOutput::GetInstance() {
    static FridayBluetoothOutput instance;
    return instance;
}

bool FridayBluetoothOutput::IsSupported() const { return false; }
bool FridayBluetoothOutput::Enable(const std::string&) { return false; }
void FridayBluetoothOutput::Disable() {}
bool FridayBluetoothOutput::IsEnabled() const { return false; }
bool FridayBluetoothOutput::IsConnected() const { return false; }
void FridayBluetoothOutput::Feed(const int16_t*, int) {}

#endif
