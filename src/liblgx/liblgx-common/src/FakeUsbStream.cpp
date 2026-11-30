#include "FakeUsbStream.h"

#include <algorithm>

FakeUsbStream::FakeUsbStream() : _frameData(CHUNK_BYTES, 0) {
    _dump = fopen("dump.bin", "rb");
    if (!_dump) {
        fprintf(stderr, "[FakeUsbStream] Failed to open 'dump.bin'\n");
    }
}

FakeUsbStream::~FakeUsbStream() {
    shutdownStream();
}

bool FakeUsbStream::deviceAvailable(lgx2::DeviceType) {
    return _dump != nullptr;
}

void FakeUsbStream::streamSetupCommands(lgx2::DeviceType) {
    // No-op
}

void FakeUsbStream::queueFrameRead(std::function<void(uint8_t *, uint32_t)> *onData) {
    _onFrameDataCallback = onData;
}

void FakeUsbStream::update() {
    if (!_dump || _frameData.empty()) {
        return;
    }

    size_t bytesRead = fread(_frameData.data(), 1, _frameData.size(), _dump);
    if (bytesRead == 0 && feof(_dump)) {
        rewind(_dump);
        bytesRead = fread(_frameData.data(), 1, _frameData.size(), _dump);
    } else if (bytesRead < _frameData.size() && feof(_dump)) {
        rewind(_dump);
    }

    if (bytesRead > 0) {
        if (bytesRead < _frameData.size()) {
            std::fill(_frameData.begin() + static_cast<std::ptrdiff_t>(bytesRead), _frameData.end(), 0);
        }
        if (_onFrameDataCallback) {
            (*_onFrameDataCallback)(_frameData.data(), static_cast<uint32_t>(bytesRead));
        }
    }
}

void FakeUsbStream::shutdownStream() {
    if (_dump) {
        fclose(_dump);
        _dump = nullptr;
    }
    std::vector<uint8_t>().swap(_frameData);
}
