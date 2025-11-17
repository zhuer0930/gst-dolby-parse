/******************************************************************************
 * This program is protected under international and U.S. copyright laws as
 * an unpublished work. This program is confidential and proprietary to the
 * copyright owners. Reproduction or disclosure, in whole or in part, or the
 * production of derivative works therefrom without the express permission of
 * the copyright owners is prohibited.
 *
 *                Copyright (C) 2021 by Dolby Laboratories.
 *                            All rights reserved.
 ******************************************************************************/

#include "FramerTests.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <libFramer/Framer.hpp>
#include <libFramer/FramerFactory.hpp>

using namespace std;

namespace dolby
{

void FramerFixture::runFractionalWriteTest(float fractionalFrame)
{
    constexpr auto numInputFrames = 6u;
    auto numOutputFrames = 0u;
    const unsigned char* buffer = nullptr;
    auto bytes = 0u;
    auto ts = 0LL;
    auto inputTs = 10000LL;
    auto duration = 0u;

    mFramer->reset();

    // Prepare "numInputFrames" frames
    std::vector<unsigned char> input;
    input.resize(mFrameBytes * numInputFrames);
    for (auto j = 0u; j < numInputFrames; ++j) {
        memcpy(input.data() + j * mFrameBytes, mFrameData, mFrameBytes);
    }

    // Write into framer in "fractionalFrame" chunks
    auto pos = 0u;
    while (pos < input.size()) {
        auto written = mFramer->write(
                           input.data() + pos,
                           std::min(static_cast<size_t>(mFrameBytes * fractionalFrame), input.size() - pos),
                           inputTs);
        pos += written;
        do {
            mFramer->readFrame(buffer, bytes, ts, duration);
            if (bytes == 0) {
                break;
            }
            EXPECT_TRUE(isFrameDataValid(buffer, bytes));
            EXPECT_TRUE(mListener.isFrameAvailable());
            EXPECT_FALSE(mListener.isSpaceAvailable());
            EXPECT_NE(buffer, nullptr);
            EXPECT_EQ(bytes, mFrameBytes);
            EXPECT_EQ(duration, mFrameSamples);

            mFramer->releaseFrame();

            EXPECT_TRUE(mListener.isSpaceAvailable());
            EXPECT_FALSE(mListener.isFrameAvailable());

            if (fractionalFrame == 1.f) {
                // Note: we limit timestamp correctness testing to full frame writes only.
                EXPECT_EQ(ts, inputTs);
                // For full frame writes, ensure the timestamp written into the frame is preserved
                // when read out by incrementing the timestamp by the frame's duration on each
                // iteration.
                inputTs += duration;
            }
            ++numOutputFrames;
        } while (true);
    }
    // Do drain
    mFramer->drain();
    mFramer->readFrame(buffer, bytes, ts, duration);
    if (bytes != 0) {
        EXPECT_TRUE(isFrameDataValid(buffer, bytes));
        EXPECT_EQ(bytes, mFrameBytes);
        EXPECT_EQ(duration, mFrameSamples);
        mFramer->releaseFrame();
        ++numOutputFrames;
    }
    EXPECT_EQ(numInputFrames, numOutputFrames);
    EXPECT_EQ(mListener.getNumFrameNotifies(), numOutputFrames);
    EXPECT_EQ(mListener.getNumSpaceNotifies(), numOutputFrames);
}

}  // namespace dolby
