#include "catch_amalgamated.hpp"

#include <array>
#include <vector>

#include "FrameBuilder.h"

TEST_CASE("FrameBuilder assembles audio and video independently") {
    utils::FrameBuilder builder;
    const std::array<uint32_t, 2> first{0x01234567, 0x89abcdef};
    const uint32_t last = 0xaabbccdd;

    const auto *firstBytes = reinterpret_cast<const uint8_t *>(first.data());
    const auto *lastBytes = reinterpret_cast<const uint8_t *>(&last);

    builder.buildVideo(firstBytes, first.size());
    builder.buildAudio(lastBytes, 1);
    builder.buildVideo(lastBytes, 1);

    REQUIRE(builder.videoFrameSize() == 3);
    REQUIRE(builder.audioFrameSize() == 1);

    const auto *video = builder.completeVideoFrame();
    CHECK(video[0] == first[0]);
    CHECK(video[1] == first[1]);
    CHECK(video[2] == last);
    CHECK(builder.videoFrameSize() == 0);
    REQUIRE(builder.audioFrameSize() == 1);
    CHECK(builder.completeAudioFrame()[0] == last);
    CHECK(builder.audioFrameSize() == 0);
}

TEST_CASE("FrameBuilder stops copying at buffer capacity and accepts reuse") {
    utils::FrameBuilder builder;
    const uint32_t capacity = utils::FrameBuilder::MAX_VIDEO_WORDS;
    std::vector<uint32_t> words(capacity + 1, 0x12345678);
    words[capacity - 1] = 0x87654321;
    const auto *bytes = reinterpret_cast<const uint8_t *>(words.data());

    builder.buildVideo(bytes, words.size());
    builder.buildVideo(bytes, 1);
    REQUIRE(builder.videoFrameSize() == capacity);
    CHECK(builder.videoFrameData()[0] == words[0]);
    CHECK(builder.videoFrameData()[capacity - 1] == words[capacity - 1]);

    builder.clearVideo();
    builder.buildVideo(bytes, 1);
    REQUIRE(builder.videoFrameSize() == 1);
    CHECK(builder.completeVideoFrame()[0] == words[0]);

    builder.buildAudio(bytes, words.size());
    builder.buildAudio(bytes, 1);
    REQUIRE(builder.audioFrameSize() == utils::FrameBuilder::MAX_AUDIO_WORDS);
    CHECK(builder.completeAudioFrame()[utils::FrameBuilder::MAX_AUDIO_WORDS - 1] == words[0]);

    builder.buildAudio(bytes, 1);
    builder.clearAudio();
    CHECK(builder.audioFrameSize() == 0);
}
