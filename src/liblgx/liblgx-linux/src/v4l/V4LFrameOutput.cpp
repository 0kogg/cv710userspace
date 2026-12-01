#include "V4LFrameOutput.h"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <stdexcept>
#include <thread>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/videodev2.h>

namespace {
    // Largest frame the CV710 can deliver: 1920x1200 (WUXGA) YUY2 = 1920 * 1200 * 2 bytes.
    constexpr size_t MAX_FRAME_BYTES = 1920u * 1200u * 2u;
}

v4l::V4LFrameOutput::V4LFrameOutput(const std::string &deviceName) {
    _v4l2fd = open(deviceName.c_str(), O_RDWR);
}

v4l::V4LFrameOutput::~V4LFrameOutput() {
    shutdownVideo();
}

void v4l::V4LFrameOutput::initialiseVideo(lgx2::VideoScale) {
    if (_v4l2fd == -1) {
        throw std::runtime_error("Failed to open V4L2 Loopback device");
    }

    _frameBuffer = new uint8_t[MAX_FRAME_BYTES];
    _bufferCapacity = MAX_FRAME_BYTES;

    // Start from the native mode; the format is renegotiated in
    // videoFrameAvailable() if the source switches resolution.
    negotiateFormat(1920, 1080);
}

bool v4l::V4LFrameOutput::negotiateFormat(uint32_t width, uint32_t height) {
    if (width == 0 || height == 0 || height > _bufferCapacity / 2 / width) return false;
    const size_t frameBytes = static_cast<size_t>(width) * height * 2;
    if (width == _width && height == _height) return true;

    _newFrame = false;
    struct v4l2_format v {};
    v.type = V4L2_BUF_TYPE_VIDEO_OUTPUT;
    if (ioctl(_v4l2fd, VIDIOC_G_FMT, &v) == -1) {
        fprintf(stderr, "[V4L] Cannot query loopback device format\n");
        return false;
    }
    v.fmt.pix.width = width;
    v.fmt.pix.height = height;
    v.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV;
    v.fmt.pix.bytesperline = width * 2;
    v.fmt.pix.sizeimage = frameBytes;
    v.fmt.pix.field = V4L2_FIELD_NONE;
    if (ioctl(_v4l2fd, VIDIOC_S_FMT, &v) == -1) {
        fprintf(stderr, "[V4L] Cannot set loopback format to %ux%u\n", width, height);
        return false;
    }

    const auto &format = v.fmt.pix;
    if (format.width != width || format.height != height ||
        format.pixelformat != V4L2_PIX_FMT_YUYV || format.field != V4L2_FIELD_NONE ||
        format.bytesperline != width * 2 || format.sizeimage != frameBytes) {
        _width = 0;
        _height = 0;
        _frameBytes = 0;
        return false;
    }
    _width = width;
    _height = height;
    _frameBytes = frameBytes;
    printf("[V4L] Output format set to %ux%u YUYV (%zu bytes/frame)\n",
           _width, _height, _frameBytes);
    fflush(stdout);
    return true;
}

void v4l::V4LFrameOutput::updateMetrics(const lgx2::DisplayMetrics &metrics) {
    const auto &sig = metrics.signalInfo;
    _signalAllowed = !sig.valid || (sig.locked && !sig.outOfRange);
    if (!_signalAllowed) {
        _newFrame = false;
    }
}

void v4l::V4LFrameOutput::videoFrameAvailable(uint32_t *image, uint32_t width, uint32_t height) {
    if (!image || !_frameBuffer || width < 2 || (width & 1u) != 0 || height == 0) return;
    if (!_signalAllowed) return;

    if (width != _width || height != _height) {
        if (!negotiateFormat(width, height)) {
            // The consumer may be holding a fixed format; drop rather than
            // corrupt the loopback stream with a wrongly sized frame.
            if (++_droppedMismatch <= 5 || (_droppedMismatch % 120) == 0) {
                printf("[V4L] Dropped %ux%u frame: loopback did not accept the requested YUYV layout\n",
                       width, height);
                fflush(stdout);
            }
            return;
        }
    }

    memcpy(_frameBuffer, image, _frameBytes);
    _newFrame = true;
}

void v4l::V4LFrameOutput::videoFrameAvailable(uint32_t *image) {
    videoFrameAvailable(image, 1920, 1080);
}

void v4l::V4LFrameOutput::display() {
    // CV-17: never re-write the same frame. Previously this ran on every
    // main-loop iteration (~CPU speed) and flooded the loopback device.
    if (!_newFrame || _frameBytes == 0 || _v4l2fd == -1 || !_frameBuffer) return;
    _newFrame = false;

    size_t totalWritten = 0;
    int eagainRetries = 0;
    constexpr int kMaxEagainRetries = 10;

    while (totalWritten < _frameBytes) {
        ssize_t n = write(_v4l2fd, _frameBuffer + totalWritten, _frameBytes - totalWritten);
        if (n > 0) {
            totalWritten += static_cast<size_t>(n);
            eagainRetries = 0;
            continue;
        }
        if (n == 0) {
            fprintf(stderr, "[V4L] Short write (EOF after %zu of %zu bytes); stopping V4L2 output\n",
                    totalWritten, _frameBytes);
            shutdownVideo();
            throw std::runtime_error("V4L2 loopback write returned 0 (device closed)");
        }
        if (errno == EINTR) {
            continue;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            if (++eagainRetries <= kMaxEagainRetries) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                continue;
            }
            fprintf(stderr, "[V4L] Write timed out with EAGAIN after %zu of %zu bytes\n",
                    totalWritten, _frameBytes);
            if (totalWritten > 0) {
                shutdownVideo();
                throw std::runtime_error("V4L2 loopback write stalled mid-frame (EAGAIN)");
            }
            return;
        }
        int err = errno;
        fprintf(stderr, "[V4L] Write failed after %zu of %zu bytes: %s\n",
                totalWritten, _frameBytes, strerror(err));
        shutdownVideo();
        throw std::runtime_error(std::string("V4L2 loopback write failed: ") + strerror(err));
    }
}

void v4l::V4LFrameOutput::shutdownVideo() {
    if (_frameBuffer) {
        delete[] _frameBuffer;
        _frameBuffer = nullptr;
    }
    if (_v4l2fd != -1) {
        close(_v4l2fd);
        _v4l2fd = -1;
    }
}
