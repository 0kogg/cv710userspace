// CV-23: parser regression tests for the "skewed lines" fix.
//
// A frame whose word count differs from the locked geometry is corrupt by
// construction - a single word lost/duplicated mid-frame shifts every
// following scanline by 1 word (2 px). The parser must DROP such frames
// instead of padding/presenting them, and must automatically re-anchor the
// parser (CV-23b: parser-only; mid-stream FPGA/FX3 writes were field-tested
// and are destructive) when a persistent corrupt streak builds up while the
// receiver is locked - capped at kMaxAutoResyncs per stuck episode.
// when a persistent corrupt streak builds up while the receiver is locked.

#include "catch_amalgamated.hpp"

#include "lgxdevice.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>

namespace {

constexpr uint32_t kC0 = 0xC0FFFF00u;
constexpr uint32_t kC1 = 0xC1FFFF00u;
constexpr uint32_t k1080P_WORDS = 1920u * 1080u / 2u;

// Genuine C0 metadata word: b1 = 0x01, b3 = (b0+b1+b2-0x40) & 0xFF (PROTOCOL.md).
uint32_t c0Meta(uint8_t seq, uint8_t flags) {
    uint8_t tb0 = seq, tb1 = 0x01, tb2 = flags;
    uint8_t tb3 = static_cast<uint8_t>(tb0 + tb1 + tb2 - 0x40);
    return (static_cast<uint32_t>(tb3) << 24) | (static_cast<uint32_t>(tb2) << 16) |
           (static_cast<uint32_t>(tb1) << 8) | tb0;
}

// Genuine C1 trailer: seq must match, b4 = (tb0+tb1+tb2+tb3-0x3F) & 0xFF.
void c1Trailer(uint8_t seq, uint8_t tb1, uint8_t flags, uint32_t &t1, uint32_t &t2) {
    uint8_t tb0 = seq, tb2 = flags, tb3 = 0x00;
    uint8_t chk = static_cast<uint8_t>(tb0 + tb1 + tb2 + tb3 - 0x3F);
    t1 = (static_cast<uint32_t>(tb3) << 24) | (static_cast<uint32_t>(tb2) << 16) |
         (static_cast<uint32_t>(tb1) << 8) | tb0;
    t2 = chk;
}

// One complete synthetic frame: C0 + meta + N pixel words + C1 + trailer.
// `c0flags` is the C0 metadata b2 byte (bit 7 = FPGA interlace flag).
std::vector<uint32_t> makeFrame(uint32_t seq, uint32_t pixelWords,
                                uint8_t c0flags = 0x04, uint8_t c1Byte1 = 0x02) {
    std::vector<uint32_t> f;
    f.reserve(pixelWords + 5);
    f.push_back(kC0);
    f.push_back(c0Meta(static_cast<uint8_t>(seq), c0flags));
    for (uint32_t i = 0; i < pixelWords; i++) {
        // Never equals any marker word (0xC0FFFF00 / 0xC1FFFF00 / 0x58FFFF00).
        f.push_back(0x10108010u | (i & 0x0Fu));
    }
    f.push_back(kC1);
    uint32_t t1, t2;
    c1Trailer(static_cast<uint8_t>(seq), c1Byte1, 0x04, t1, t2);
    f.push_back(t1);
    f.push_back(t2);
    return f;
}

class MockStream : public lgx2::Stream {
public:
    lgx2::VideoSignalInfo sig{};
    std::function<void(uint8_t *, uint32_t)> *cb = nullptr;

    bool deviceAvailable(lgx2::DeviceType) override { return true; }
    void streamSetupCommands(lgx2::DeviceType) override {}
    void queueFrameRead(std::function<void(uint8_t *, uint32_t)> *onData) override { cb = onData; }
    void update() override {}
    void shutdownStream() override {}
    lgx2::VideoSignalInfo getVideoSignalInfo() const override { return sig; }

    void call(const std::vector<uint32_t> &frame) {
        REQUIRE(cb != nullptr);
        (*cb)(reinterpret_cast<uint8_t *>(const_cast<uint32_t *>(frame.data())),
              static_cast<uint32_t>(frame.size() * 4));
    }
};

class CountingVideoOutput : public lgx2::VideoOutput {
public:
    int frames = 0;
    uint32_t lastW = 0;
    uint32_t lastH = 0;
    bool lastInterlaced = false;
    void initialiseVideo(lgx2::VideoScale scale) override { (void)scale; }
    void videoFrameAvailable(uint32_t *image) override { (void)image; frames++; }
    void videoFrameAvailable(uint32_t *image, uint32_t w, uint32_t h) override {
        lastW = w; lastH = h;
        videoFrameAvailable(image);
    }
    void videoFrameAvailable(uint32_t *image, uint32_t w, uint32_t h, bool interlaced) override {
        lastInterlaced = interlaced;
        videoFrameAvailable(image, w, h);
    }
    void display() override {}
    void shutdownVideo() override {}
};

class NullAudioOut : public lgx2::AudioOutput {
public:
    void initialiseAudio() override {}
    void audioFrameAvailable(uint32_t *a, uint32_t len) override { (void)a; (void)len; }
    void render() override {}
    void shutdownAudio() override {}
};

class RateTrackingAudioOutput : public NullAudioOut {
public:
    uint32_t rate{48000};
    unsigned clears{0};
    std::vector<uint32_t> packetRates;

    void clearAudio() override { ++clears; }
    void setAudioSampleRate(uint32_t newRate) override { rate = newRate; }
    void audioFrameAvailable(uint32_t *, uint32_t) override { packetRates.push_back(rate); }
};

class RunErrorSink : public lgx2::ErrorSink {
public:
    bool catchErrors(const std::function<void()> &run) override { run(); return true; }
};

} // namespace

TEST_CASE("Confirmed audio rates are adopted before their first packet", "[parser]") {
    MockStream stream;
    stream.sig.valid = true;
    stream.sig.locked = true;
    stream.sig.audioLocked = true;
    stream.sig.audioSampleRate = 44100;
    stream.sig.audioRateValid = true;
    RateTrackingAudioOutput audio;
    lgx2::Device device{&stream, nullptr, &audio, nullptr, nullptr};
    REQUIRE(device.initialise(lgx2::DeviceType::CV710, lgx2::VideoScale::Full));
    REQUIRE(audio.rate == 44100);

    stream.call(makeFrame(1, k1080P_WORDS));
    stream.call(makeFrame(2, k1080P_WORDS));
    std::vector<uint32_t> packet(2 + 512 / 4);
    packet[0] = 0x58FFFF00u;
    packet[1] = 0x00020000u; // 512 payload bytes

    stream.sig.audioSampleRate = 96000;
    stream.sig.audioRateValid = false;
    stream.call(packet);
    REQUIRE(audio.packetRates == std::vector<uint32_t>{44100});
    REQUIRE(audio.clears == 1);

    stream.sig.audioRateValid = true;
    stream.call(packet);
    stream.call(packet);
    REQUIRE(audio.packetRates == std::vector<uint32_t>{44100, 96000, 96000});
    REQUIRE(audio.clears == 2);
}

TEST_CASE("C1 accepts a different byte 1 with a valid checksum and sequence", "[parser]") {
    MockStream stream;
    CountingVideoOutput vo;
    NullAudioOut ao;
    RunErrorSink sink;
    lgx2::Device device{&stream, &vo, &ao, nullptr, &sink};
    REQUIRE(device.initialise(lgx2::DeviceType::CV710, lgx2::VideoScale::Full));

    stream.call(makeFrame(1, k1080P_WORDS, 0x04, 0x03));
    REQUIRE(vo.frames == 1);
}

TEST_CASE("Same-raster scan changes are confirmed before delivery", "[parser]") {
    MockStream stream;
    CountingVideoOutput video;
    lgx2::Device device{&stream, &video, nullptr, nullptr, nullptr};
    REQUIRE(device.initialise(lgx2::DeviceType::CV710, lgx2::VideoScale::Full));

    stream.call(makeFrame(1, k1080P_WORDS));
    REQUIRE(video.frames == 1);
    REQUIRE_FALSE(video.lastInterlaced);

    for (uint32_t seq = 2; seq <= 5; ++seq) {
        stream.call(makeFrame(seq, k1080P_WORDS / 2, 0x84));
        REQUIRE(video.frames == 1);
    }
    stream.call(makeFrame(6, k1080P_WORDS / 2, 0x85));
    REQUIRE(video.frames == 2);
    REQUIRE(video.lastInterlaced);
    REQUIRE(video.lastW == 1920);
    REQUIRE(video.lastH == 1080);

    for (uint32_t seq = 7; seq <= 9; ++seq) {
        stream.call(makeFrame(seq, k1080P_WORDS));
        REQUIRE(video.frames == 2);
    }
    stream.call(makeFrame(10, k1080P_WORDS));
    REQUIRE(video.frames == 3);
    REQUIRE_FALSE(video.lastInterlaced);
}

TEST_CASE("CV-23: exact-size locked frame is presented, corrupt frame is dropped", "[parser]") {
    MockStream stream;
    CountingVideoOutput vo;
    NullAudioOut ao;
    RunErrorSink sink;
    lgx2::Device device{&stream, &vo, &ao, nullptr, &sink};
    device.initialise(lgx2::DeviceType::CV710, lgx2::VideoScale::Full);
    REQUIRE(stream.cb != nullptr);

    // Lock + deliver a clean 1080p frame.
    auto exact = makeFrame(1, k1080P_WORDS);
    stream.call(exact);
    REQUIRE(vo.frames == 1);

    // One word short = the row-stride skew trigger: presenting it would shift
    // every following scanline by 1 word. Must be dropped, not padded+presented.
    auto shortFrame = makeFrame(2, k1080P_WORDS - 1);
    stream.call(shortFrame);
    REQUIRE(vo.frames == 1); // not presented

    // The next clean frame re-anchors and presents again.
    auto exact2 = makeFrame(3, k1080P_WORDS);
    stream.call(exact2);
    REQUIRE(vo.frames == 2);
}

TEST_CASE("CV-23b: persistent corrupt stream auto re-anchors the parser, capped per episode", "[parser]") {
    MockStream stream;
    stream.sig.locked = true;
    stream.sig.activeWidth = 1920;
    stream.sig.activeHeight = 1080;
    CountingVideoOutput vo;
    NullAudioOut ao;
    RunErrorSink sink;
    lgx2::Device device{&stream, &vo, &ao, nullptr, &sink};
    device.initialise(lgx2::DeviceType::CV710, lgx2::VideoScale::Full);

    // Phase A: 60 consecutive off-by-one frames while the receiver is locked
    // => the parser auto re-anchors once (never presents a corrupt frame).
    for (uint32_t s = 1; s <= 60; s++) {
        stream.call(makeFrame(s, k1080P_WORDS - 1));
    }
    REQUIRE(device.autoResyncCount() == 1);
    REQUIRE(vo.frames == 0);

    // Phase B: the streak rebuilds (the re-anchor reset it) - one more attempt.
    for (uint32_t s = 61; s <= 120; s++) {
        stream.call(makeFrame(s, k1080P_WORDS - 1));
    }
    REQUIRE(device.autoResyncCount() == 2);

    // Phase C: still no valid frame - the per-episode cap holds; it must not
    // loop forever (this is the loop the old software replug got stuck in).
    for (uint32_t s = 121; s <= 180; s++) {
        stream.call(makeFrame(s, k1080P_WORDS - 1));
    }
    REQUIRE(device.autoResyncCount() == 2);

    // Phase D: a clean frame presents and ends the stuck episode; a fresh
    // 60-frame corrupt run is allowed to re-anchor again.
    stream.call(makeFrame(181, k1080P_WORDS));
    REQUIRE(vo.frames == 1);
    for (uint32_t s = 182; s <= 241; s++) {
        stream.call(makeFrame(s, k1080P_WORDS - 1));
    }
    REQUIRE(device.autoResyncCount() == 3);
}

// CV-28k: some SD firmware sets the FPGA C0 interlace bit (b2 bit 7) spuriously
// for progressive 480p (and flaps it). Because each "field" is a full 480 lines
// (172,800 words), trusting the bit wove the picture into a double-height
// 720x960 comb. When the receiver is locked and measures a progressive frame
// whose word count matches, the frame must be presented progressive.
TEST_CASE("CV-28k: spurious C0 interlace bit on SD does not force weaving", "[parser]") {
    MockStream stream;
    stream.sig.locked = true;
    stream.sig.activeWidth = 720;
    stream.sig.activeHeight = 480;
    stream.sig.interlaced = false;  // ADV7604 measures 720x480p
    CountingVideoOutput vo;
    NullAudioOut ao;
    RunErrorSink sink;
    lgx2::Device device{&stream, &vo, &ao, nullptr, &sink};
    device.initialise(lgx2::DeviceType::CV710, lgx2::VideoScale::Full);

    // 480p frame word count with the C0 interlace bit set (0x84).
    constexpr uint32_t k480pWords = 720u * 480u / 2u;
    for (uint32_t s = 1; s <= 8; s++) {
        stream.call(makeFrame(s, k480pWords, 0x84));
    }
    REQUIRE(vo.frames >= 1);
    CHECK(vo.lastW == 720);
    CHECK(vo.lastH == 480);  // progressive, not the woven 960
}

// And the 1080i field case must NOT regress: a 518,400-word field with the
// receiver reporting progressive (a transient) still weaves to 1920x1080.
TEST_CASE("CV-28k: genuine 1080i fields still weave when the flag is set", "[parser]") {
    MockStream stream;
    stream.sig.locked = true;
    stream.sig.activeWidth = 1920;
    stream.sig.activeHeight = 540;   // 1080i is reported as a 540-line field
    stream.sig.interlaced = false;   // transient: receiver momentarily says p
    CountingVideoOutput vo;
    NullAudioOut ao;
    RunErrorSink sink;
    lgx2::Device device{&stream, &vo, &ao, nullptr, &sink};
    device.initialise(lgx2::DeviceType::CV710, lgx2::VideoScale::Full);

    constexpr uint32_t k1080iFieldWords = 1920u * 540u / 2u;  // 518,400
    for (uint32_t s = 1; s <= 8; s++) {
        stream.call(makeFrame(s, k1080iFieldWords, 0x84));
    }
    REQUIRE(vo.frames >= 1);
    CHECK(vo.lastW == 1920);
    CHECK(vo.lastH == 1080);  // woven, not a 1920x540 progressive frame
}
