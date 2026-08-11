#include "friday_audio_codec.h"

#include "friday_bluetooth.h"

int FridayAudioCodec::Write(const int16_t* data, int samples) {
    auto& bt = FridayBluetoothOutput::GetInstance();
    if (bt.IsEnabled() && bt.IsConnected()) {
        bt.Feed(data, samples);
        return samples;
    }

    if (!wired_amp_enabled_.load()) {
        return samples;
    }

    return NoAudioCodec::Write(data, samples);
}
