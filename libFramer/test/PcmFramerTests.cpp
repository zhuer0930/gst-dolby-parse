/******************************************************************************
 * This program is protected under international and U.S. copyright laws as
 * an unpublished work. This program is confidential and proprietary to the
 * copyright owners. Reproduction or disclosure, in whole or in part, or the
 * production of derivative works therefrom without the express permission of
 * the copyright owners is prohibited.
 *
 *                Copyright (C) 2021-2021 by Dolby Laboratories.
 *                            All rights reserved.
 ******************************************************************************/

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <libFramer/FramerFactory.hpp>
#include <libFramer/PcmFramer.hpp>

#include "FramerTests.hpp"

using namespace std;

namespace dolby
{

// Test fixture for setting up an PcmFramer with some known data.
class PcmFramerFixture : public FramerFixture
{
public:
    static constexpr auto kFrameSize = 4u;
    static constexpr auto kFrameSamples = 1536u;
    static constexpr auto kFrameBytes = kFrameSamples * kFrameSize;

private:
    const unsigned char* getFrameData() const
    {
        static unsigned char data[kFrameBytes];
        static auto isInitialized = false;
        if (!isInitialized) {
            isInitialized = true;
            for (auto i = 0u; i < kFrameBytes; ++i) {
                data[i] = static_cast<unsigned char>(rand() % 256);
            }
        }
        return data;
    }

protected:
    PcmFramerFixture()
        : FramerFixture(getFrameData(), kFrameBytes, kFrameSamples) {}

    std::unique_ptr<dolby::Framer> createFramer() override
    {
        return FramerFactory::create(FramerFactory::AudioFormat::PCM, kFrameSize, kFrameSamples);
    }

    bool isFrameDataValid(const unsigned char* buffer, size_t bytes) override
    {
        return (bytes == kFrameBytes) && (memcmp(buffer, getFrameData(), bytes) == 0);
    }

    void doWriteDrainReadRelease(size_t numBytes);
};

TEST_F(PcmFramerFixture, OneAndTwoThirdFrameWriteReadRelease)
{
    runFractionalWriteTest(1.67f);
}

TEST_F(PcmFramerFixture, TwoThirdsFrameWriteReadRelease)
{
    runFractionalWriteTest(0.67f);
}

TEST_F(PcmFramerFixture, SingleFrameWriteReadRelease)
{
    runFractionalWriteTest(1.f);
}

/* FIXME:: Fix implementation hang
TEST_F(PcmFramerFixture, OneByteWriteReadRelease)
{
    runFractionalWriteTest(1.f / kFrameBytes);
} */

void PcmFramerFixture::doWriteDrainReadRelease(size_t numBytes)
{
    const unsigned char* buffer = nullptr;
    auto bytes = 0u;
    auto ts = 0LL;
    constexpr auto kInputTs = 10000u;
    auto duration = 0u;
    const auto kNumBytesRounded = (numBytes / kFrameSize) * kFrameSize;

    mFramer->reset();

    // Prepare fractional frame and write it into the framer
    std::vector<unsigned char> input;
    input.resize(numBytes);
    memcpy(input.data(), mFrameData, input.size());
    auto written = mFramer->write(input.data(), input.size(), kInputTs);
    ASSERT_EQ(written, kNumBytesRounded);

    // Writing a fraction of a frame should not trigger frame available for reading
    mFramer->readFrame(buffer, bytes, ts, duration);
    EXPECT_EQ(buffer, nullptr);
    EXPECT_EQ(bytes, 0u);
    EXPECT_EQ(ts, 0ll);
    EXPECT_EQ(duration, 0u);
    EXPECT_TRUE(mListener.isSpaceAvailable());
    EXPECT_FALSE(mListener.isFrameAvailable());

    // Test drain functionality
    mFramer->drain();
    mFramer->readFrame(buffer, bytes, ts, duration);
    ASSERT_EQ(0, memcmp(buffer, input.data(), bytes));
    ASSERT_EQ(bytes, kNumBytesRounded);
    ASSERT_EQ(ts, kInputTs);
    ASSERT_EQ(duration, kNumBytesRounded / kFrameSize);
    EXPECT_TRUE(mListener.isFrameAvailable());
    EXPECT_FALSE(mListener.isSpaceAvailable());

    mFramer->releaseFrame();
    EXPECT_TRUE(mListener.isSpaceAvailable());
    EXPECT_FALSE(mListener.isFrameAvailable());
}

TEST_F(PcmFramerFixture, WriteDrainReadRelease)
{
    constexpr auto kFractionalFrameDivisor = 3u;
    // Write a fraction of a whole frame up to the last PCM sample boundary
    doWriteDrainReadRelease(((kFrameBytes / kFractionalFrameDivisor) / kFrameSize) * kFrameSize);
}

TEST_F(PcmFramerFixture, PartialSampleWriteDrainReadRelease)
{
    constexpr auto kFractionalFrameDivisor = 3u;
    // Write a fraction of a whole frame up to the last PCM sample boundary
    // and append a partial PCM sample of (kFrameSize - 1) bytes at the end.
    doWriteDrainReadRelease(((kFrameBytes / kFractionalFrameDivisor) / kFrameSize) * kFrameSize +
                            (kFrameSize - 1));
}

}  // namespace dolby
