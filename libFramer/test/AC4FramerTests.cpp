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
#include <libFramer/AC4Framer.hpp>
#include <libFramer/FramerFactory.hpp>

#include "FramerTests.hpp"
#include "one_frame_ac4.inc"

using namespace std;

namespace dolby
{

// Test fixture for setting up an AC4Framer with some known data.
class AC4FramerFixture : public FramerFixture
{
protected:
    AC4FramerFixture()
        : FramerFixture(one_frame_ac4, sizeof(one_frame_ac4) / sizeof(one_frame_ac4[0]),
                        one_frame_ac4_duration_samples) {}

    std::unique_ptr<dolby::Framer> createFramer() override
    {
        return FramerFactory::create(FramerFactory::AudioFormat::AC4);
    }

    bool isFrameDataValid(const unsigned char* buffer, size_t bytes) override
    {
        return (bytes == mFrameBytes) && (memcmp(buffer, one_frame_ac4, mFrameBytes) == 0);
    }
};

TEST_F(AC4FramerFixture, OneAndTwoThirdFrameWriteReadRelease)
{
    runFractionalWriteTest(1.67f);
}

TEST_F(AC4FramerFixture, TwoThirdsFrameWriteReadRelease)
{
    runFractionalWriteTest(0.67f);
}

TEST_F(AC4FramerFixture, SingleFrameWriteReadRelease)
{
    runFractionalWriteTest(1.f);
}

TEST_F(AC4FramerFixture, OneByteWriteReadRelease)
{
    runFractionalWriteTest(1.f / mFrameBytes);
}

}  // namespace dolby
