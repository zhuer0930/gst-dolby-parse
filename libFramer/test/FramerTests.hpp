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

#include <libFramer/Framer.hpp>
#include <libFramer/FramerFactory.hpp>

using namespace std;

namespace dolby
{

class Listener : public dolby::Framer::Listener
{
public:
    ~Listener() = default;
    void onFrameAvailable() override
    {
        ++mNumFrameNotifies;
        mIsFrameAvailable = true;
        mIsSpaceAvailable = false;
    }
    void onDrain() override
    {
        ++mNumFrameNotifies;
        mIsFrameAvailable = true;
        mIsSpaceAvailable = false;
    }
    void onSpaceAvailable() override
    {
        ++mNumSpaceNotifies;
        mIsSpaceAvailable = true;
        mIsFrameAvailable = false;
    }

    unsigned int getNumFrameNotifies() const
    {
        return mNumFrameNotifies;
    }
    unsigned int getNumSpaceNotifies() const
    {
        return mNumSpaceNotifies;
    }
    bool isFrameAvailable() const
    {
        return mIsFrameAvailable;
    }
    bool isSpaceAvailable() const
    {
        return mIsSpaceAvailable;
    }

private:
    unsigned int mNumFrameNotifies = 0;
    unsigned int mNumSpaceNotifies = 0;
    bool mIsFrameAvailable = false;
    bool mIsSpaceAvailable = true;
};

// Test fixture for setting up an framer with some known data.
class FramerFixture : public testing::Test
{
protected:
    FramerFixture(const unsigned char* frameData, size_t frameBytes, size_t frameSamples)
        : mFrameData(frameData)
        , mFrameBytes(frameBytes)
        , mFrameSamples(frameSamples) {}

    void runFractionalWriteTest(float fractionalFrame);

    virtual bool isFrameDataValid(const unsigned char* buffer, size_t bytes) = 0;
    virtual std::unique_ptr<Framer> createFramer() = 0;

    void SetUp() override
    {
        mFramer = createFramer();
        mFramer->addListener(mListener);
    }

    void TearDown() override
    {
        mFramer->removeListener(mListener);
        mFramer = nullptr;
    }

    std::unique_ptr<Framer> mFramer;
    Listener mListener;

    const unsigned char* mFrameData;
    size_t mFrameBytes;
    size_t mFrameSamples;
};

}  // namespace dolby
