#include "AoAudioOutput.h"

#include <ao/ao.h>

namespace ao {

    AoAudioOutput::~AoAudioOutput() {
        shutdownAudio();
    }

    void AoAudioOutput::initialiseAudio() {
        ao_initialize();
        _initialised = true;

        ao_sample_format format{};
        format.bits = 16;
        format.rate = 48000;
        format.channels = 2;
        format.byte_format = AO_FMT_LITTLE;
        format.matrix = const_cast<char*>("L,R");

        _device = ao_open_live(0, &format, nullptr);
    }

    void AoAudioOutput::audioFrameAvailable(uint32_t *audio, uint32_t byteLength) {
        if (byteLength == 0 || audio == nullptr || !_device) return;
        ao_play(_device, (char *) audio, byteLength);
    }

    void AoAudioOutput::render() {

    }

    void AoAudioOutput::shutdownAudio() {
        if (_device) {
            ao_close(_device);
            _device = nullptr;
        }
        if (_initialised) {
            ao_shutdown();
            _initialised = false;
        }
    }
}