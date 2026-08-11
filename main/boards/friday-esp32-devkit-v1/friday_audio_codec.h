#ifndef _FRIDAY_AUDIO_CODEC_H_
#define _FRIDAY_AUDIO_CODEC_H_

#include "codecs/no_audio_codec.h"

#include <atomic>

// Wired MAX98357A output by default. When Bluetooth A2DP output is enabled
// and connected to Z-BEAT, playback is routed to Bluetooth instead and the
// wired amplifier is left idle (see the output-selection rule in the board README).
class FridayAudioCodec : public NoAudioCodecSimplex {
public:
    using NoAudioCodecSimplex::NoAudioCodecSimplex;

    // MCP self.friday.set_amp: lets FRIDAY mute the wired speaker independent
    // of the Bluetooth switch (e.g. while only using Bluetooth output).
    void SetWiredAmpEnabled(bool enabled) { wired_amp_enabled_.store(enabled); }
    bool IsWiredAmpEnabled() const { return wired_amp_enabled_.load(); }

protected:
    int Write(const int16_t* data, int samples) override;

private:
    std::atomic<bool> wired_amp_enabled_{true};
};

#endif  // _FRIDAY_AUDIO_CODEC_H_
