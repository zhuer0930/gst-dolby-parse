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

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <libFramer/FramerFactory.hpp>
#include <libFramer/MATFramer.hpp>

#include "FramerTests.hpp"
#include "one_frame_mat.inc"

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

// Test fixture for setting up a MATFramer with some known data.
class MATFramerFixture
    : public FramerFixture
    , public ::testing::WithParamInterface<FrameSpecification>
{
protected:
    MATFramerFixture()
        : FramerFixture(std::get<FRAME_SPECIFICATION_DATA_INDEX>(GetParam()),
                        std::get<FRAME_SPECIFICATION_BYTES_INDEX>(GetParam()),
                        std::get<FRAME_SPECIFICATION_SAMPLES_INDEX>(GetParam())) {}

    std::unique_ptr<dolby::Framer> createFramer() override
    {
        return FramerFactory::create(FramerFactory::AudioFormat::MAT);
    }

    bool isFrameDataValid(const unsigned char* buffer, size_t bytes) override
    {
        return (bytes == mFrameBytes) && (memcmp(buffer, mFrameData, mFrameBytes) == 0);
    }
};

TEST_P(MATFramerFixture, OneAndTwoThirdFrameWriteReadRelease)
{
    runFractionalWriteTest(1.67f);
}

TEST_P(MATFramerFixture, TwoThirdsFrameWriteReadRelease)
{
    runFractionalWriteTest(0.67f);
}

TEST_P(MATFramerFixture, SingleFrameWriteReadRelease)
{
    runFractionalWriteTest(1.f);
}

TEST_P(MATFramerFixture, OneByteWriteReadRelease)
{
    runFractionalWriteTest(1.f / mFrameBytes);
}

static std::vector<FrameSpecification> getFrames()
{
    std::vector<FrameSpecification> result;
    result.emplace_back(one_frame_mat, sizeof(one_frame_mat) / sizeof(one_frame_mat[0]),
                        one_frame_mat_samples, "one_frame");
    return result;
}

INSTANTIATE_TEST_CASE_P(MATFramer, MATFramerFixture, ::testing::ValuesIn(getFrames()),
                        [](const testing::TestParamInfo<FrameSpecification>& info)
{
    return std::get<FRAME_SPECIFICATION_NAME_INDEX>(info.param);
});

}  // namespace dolby