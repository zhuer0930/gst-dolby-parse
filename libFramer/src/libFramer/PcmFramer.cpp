/******************************************************************************
 *  This program is protected under international and U.S. copyright laws as
 *  an unpublished work. This program is confidential and proprietary to the
 *  copyright owners. Reproduction or disclosure, in whole or in part, or the
 *  production of derivative works therefrom without the express permission of
 *  the copyright owners is prohibited.
 *
 *                 Copyright (C) 2018-2021 by Dolby Laboratories,
 *                             All rights reserved.
 ******************************************************************************/

#include "PcmFramer.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>

namespace dolby
{

PcmFramer::PcmFramer(unsigned int frameSize, unsigned int blockSize)
    : Framer()
    , mFrameSize(frameSize)
    , mBlockSize(blockSize)
{
    mBuffer.resize(mBlockSize * mFrameSize, 0);
}

void PcmFramer::readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                          unsigned int& duration)
{
    buffer = nullptr;
    bytes = 0u;
    ts = 0ll;
    duration = 0u;
    if (mFrameComplete) {
        buffer = mBuffer.data();
        bytes = mBytesInBuffer;
        ts = mTimestamp;
        duration = mDuration;
    }
}

void PcmFramer::releaseFrame()
{
    mBytesInBuffer = 0;
    mFrameComplete = false;
    notifySpaceAvailable();
}

void PcmFramer::drain()
{
    if (mBytesInBuffer) {
        mFrameComplete = true;
        mDuration = mBytesInBuffer / mFrameSize;
        notifyDrain();
    }
}

void PcmFramer::setBlockSize(unsigned int blockSize)
{
    mBlockSize = blockSize;
    mBuffer.resize(mBlockSize * mFrameSize, 0);
}

unsigned int PcmFramer::write(const unsigned char* buffer, unsigned int bytes,
                              long long timestamp)
{
    mTimestamp = timestamp;
    bytes = bytes / mFrameSize * mFrameSize;  // Write complete frames
    const int bytesToConsume =
        std::min(bytes, static_cast<unsigned int>(mBuffer.size() - mBytesInBuffer));
    memcpy(&mBuffer[mBytesInBuffer], &buffer[0], bytesToConsume);
    mBytesInBuffer += bytesToConsume;

    if (mBytesInBuffer == mBuffer.size()) {
        mFrameComplete = true;
        mDuration = mBlockSize;
        notifyFrameAvailable();
    }

    return bytesToConsume;
}

}  // namespace dolby
