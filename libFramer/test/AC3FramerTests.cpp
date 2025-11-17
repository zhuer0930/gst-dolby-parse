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
#include <libFramer/AC3Framer.hpp>
#include <libFramer/FramerFactory.hpp>

#include "FramerTests.hpp"
#include "one_frame_eac3.inc"
#include "one_timeslice_eac3.inc"

using namespace std;

namespace dolby
{

enum {
    FRAME_SPECIFICATION_DATA_INDEX = 0,
    FRAME_SPECIFICATION_BYTES_INDEX,
    FRAME_SPECIFICATION_SAMPLES_INDEX,
    FRAME_SPECIFICATION_NAME_INDEX
};

using FrameSpecification = std::tuple<const uint8_t*, size_t, size_t, std::string>;

// Test fixture for setting up an AC3Framer with some known data.
class AC3FramerFixture
    : public FramerFixture
    , public ::testing::WithParamInterface<FrameSpecification>
{
protected:
    AC3FramerFixture()
        : FramerFixture(std::get<FRAME_SPECIFICATION_DATA_INDEX>(GetParam()),
                        std::get<FRAME_SPECIFICATION_BYTES_INDEX>(GetParam()),
                        std::get<FRAME_SPECIFICATION_SAMPLES_INDEX>(GetParam())) {}

    std::unique_ptr<dolby::Framer> createFramer() override
    {
        return FramerFactory::create(FramerFactory::AudioFormat::E_AC3);
    }

    bool isFrameDataValid(const unsigned char* buffer, size_t bytes) override
    {
        return (bytes == mFrameBytes) && (memcmp(buffer, mFrameData, mFrameBytes) == 0);
    }
};

TEST_P(AC3FramerFixture, OneAndTwoThirdFrameWriteReadRelease)
{
    runFractionalWriteTest(1.67f);
}

TEST_P(AC3FramerFixture, TwoThirdsFrameWriteReadRelease)
{
    runFractionalWriteTest(0.67f);
}

TEST_P(AC3FramerFixture, SingleFrameWriteReadRelease)
{
    runFractionalWriteTest(1.f);
}

TEST_P(AC3FramerFixture, OneByteWriteReadRelease)
{
    runFractionalWriteTest(1.f / mFrameBytes);
}

static std::vector<FrameSpecification> getFrames()
{
    std::vector<FrameSpecification> result;
    result.emplace_back(one_frame_eac3, sizeof(one_frame_eac3) / sizeof(one_frame_eac3[0]),
                        one_frame_eac3_samples, "one_frame");
    result.emplace_back(one_timeslice_eac3,
                        sizeof(one_timeslice_eac3) / sizeof(one_timeslice_eac3[0]),
                        one_timeslice_eac3_samples, "one_timeslice");
    return result;
}

INSTANTIATE_TEST_CASE_P(AC3Framer, AC3FramerFixture, ::testing::ValuesIn(getFrames()),
                        [](const testing::TestParamInfo<FrameSpecification>& info)
{
    return std::get<FRAME_SPECIFICATION_NAME_INDEX>(info.param);
});

}  // namespace dolby