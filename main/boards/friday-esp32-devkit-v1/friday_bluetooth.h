#ifndef _FRIDAY_BLUETOOTH_H_
#define _FRIDAY_BLUETOOTH_H_

#include <cstdint>
#include <string>

// Bluetooth A2DP source output to a paired speaker (e.g. "Z-BEAT").
//
// This targets the classic ESP32's Bluetooth Classic (Bluedroid) A2DP
// source role, which is only available on the original ESP32 silicon
// (not S3/C3), matching the hardware constraint for this board.
//
// Building this in requires enabling Bluetooth Classic + A2DP source in
// menuconfig (see main/boards/friday-esp32-devkit-v1/README.md) because the
// exact sdkconfig option names differ across ESP-IDF releases. When those
// options are not enabled, every method below is a harmless no-op so the
// wired MAX98357A path keeps working and the rest of the board still builds.
class FridayBluetoothOutput {
public:
    static FridayBluetoothOutput& GetInstance();

    // Starts the Bluetooth Classic controller/stack and begins looking for
    // `device_name` (e.g. "Z-BEAT"). Returns false if BT Classic/A2DP source
    // support was not compiled in.
    bool Enable(const std::string& device_name);

    // Disconnects (if connected) and stops the controller to save power.
    void Disable();

    bool IsSupported() const;
    bool IsEnabled() const;
    bool IsConnected() const;

    // Feeds PCM samples produced by the assistant's speaker pipeline.
    // Samples are mono, AUDIO_OUTPUT_SAMPLE_RATE. No-op unless connected.
    void Feed(const int16_t* data, int samples);

private:
    FridayBluetoothOutput() = default;
};

#endif  // _FRIDAY_BLUETOOTH_H_
