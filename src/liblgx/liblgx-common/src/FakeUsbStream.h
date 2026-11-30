#ifndef LGX2USERSPACE_FAKEUSBSTREAM_H
#define LGX2USERSPACE_FAKEUSBSTREAM_H

#include <cstdio>
#include <vector>
#include "lgxdevice.h"

class FakeUsbStream : public lgx2::Stream {
public:
    explicit FakeUsbStream();
    ~FakeUsbStream() override;

    bool deviceAvailable(lgx2::DeviceType deviceType) override;

    void streamSetupCommands(lgx2::DeviceType deviceType) override;

    void queueFrameRead(std::function<void(uint8_t *, uint32_t)> *onData) override;

    void update() override;

    void shutdownStream() override;
private:
    static constexpr size_t CHUNK_BYTES = 0x1FC000;

    std::function<void(uint8_t*, uint32_t)> *_onFrameDataCallback{nullptr};
    FILE *_dump{nullptr};
    std::vector<uint8_t> _frameData;
};


#endif //LGX2USERSPACE_FAKEUSBSTREAM_H
