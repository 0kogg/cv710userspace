#ifndef LGX2USERSPACE_OPTIONPARSER_H
#define LGX2USERSPACE_OPTIONPARSER_H

#include <memory>
#include <liblgx.h>

namespace app {
    class OptionParser {
    public:
        ~OptionParser() = default;
        bool process(int argc, char **argv);
        int exitCode() const { return _exitCode; }

        std::unique_ptr<lgx2::VideoOutput> takeVideoOutput();
        std::unique_ptr<lgx2::AudioOutput> takeAudioOutput();
        std::unique_ptr<lgx2::Logger> takeLogger();
        lgx2::DeviceType deviceType();
        std::unique_ptr<lgx2::Stream> takeStream();

        lgx2::VideoScale scale();
        const std::string &colorspace() const { return _colorspace; }
        const std::string &aspect() const { return _aspect; }
        lgx2::VideoInputSource inputSource() const { return _inputSource; }
        bool fastBootstrap() const { return _fastBootstrap; }

        // CV-28: CVX8897 hardware frame-rate conversion request ("" = leave alone).
        const std::string &cvx8897Conversion() const { return _cvx8897Conversion; }

        // CV-19: virtual audio output routing.
        const std::string &audioDevice() const { return _audioDevice; }
        bool audioLoopback() const { return _audioLoopback; }
        bool v4l2Output() const { return _v4l2Output; }
        // CV-26: -v / -V select the ChronoLogger, which also gates the throttled
        // per-frame console chatter in lgx2::Device.
        bool verbose() const { return _logger != nullptr; }

    private:
        std::unique_ptr<lgx2::VideoOutput> _videoOutput;
        std::unique_ptr<lgx2::AudioOutput> _audioOutput;
        std::unique_ptr<lgx2::Logger> _logger;
        lgx2::DeviceType _deviceType{lgx2::DeviceType::CV710};
        std::unique_ptr<lgx2::Stream> _stream;
        lgx2::VideoScale _scale{lgx2::VideoScale::Full};
        std::string _colorspace{""};
        std::string _aspect{""};
        lgx2::VideoInputSource _inputSource{lgx2::VideoInputSource::HDMI};
        bool _fastBootstrap{true};
        std::string _audioDevice{""};
        bool _audioLoopback{false};
        bool _v4l2Output{false};
        std::string _cvx8897Conversion{""};
        int _exitCode{0};

        void cleanup();
    };
}


#endif //LGX2USERSPACE_OPTIONPARSER_H
