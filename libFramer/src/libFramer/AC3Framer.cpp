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

#include "AC3Framer.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace dolby
{

#define BUFFERSIZE (2560 * 2)  // big enough to hold 2 theoretical maximum sized DD+ frames

AC3Framer::AC3Framer()
    : Framer()
    , mFrameBytesRemaining(0)
    , mIsScanning(true)
{
    mBuffer.resize(BUFFERSIZE, 0);
}

void AC3Framer::drain()
{
    if (mBytesInBuffer) {
        // Provide all remaining bytes without requiring further incoming writes.
        mFrameComplete = true;
        notifyDrain();
    }
}

void AC3Framer::readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                          unsigned int& duration)
{
    buffer = nullptr;
    bytes = 0u;
    ts = 0LL;
    duration = 0u;
    if (mFrameComplete) {
        buffer = mBuffer.data();
        bytes = mBytesInBuffer;
        ts = mTimestamp;
        duration = mDuration;
    }
}

void AC3Framer::releaseFrame()
{
    mBytesInBuffer = 0;
    mFrameComplete = false;
    notifySpaceAvailable();
}

void AC3Framer::reset()
{
    Framer::reset();
    mFrameBytesRemaining = 0;
    mIsScanning = true;
    mHeader.reset();
}

unsigned int AC3Framer::write(const unsigned char* buffer, unsigned int bytes,
                              long long timestamp)
{
    unsigned bytesConsumed = 0;
    while (1) {
        if (mIsScanning) {
            while (bytesConsumed < bytes) {
                if (mHeader.isComplete()) {
                    // The previous frame has already been released. Now write the complete header
                    // of the current frame to the buffer first before writing new bytes.
                    const unsigned int maxBufferSize = mBytesInBuffer + mHeader.getFrameSizeBytes();
                    if (maxBufferSize > mBuffer.size()) {
                        mBuffer.resize(maxBufferSize);
                    }

                    mIsScanning = false;
                    std::memcpy(&mBuffer[mBytesInBuffer], mHeader.getHeader(),
                                AC3Header::kHeaderSizeBytes);
                    mBytesInBuffer += AC3Header::kHeaderSizeBytes;

                    mFrameBytesRemaining =
                        mHeader.getFrameSizeBytes() - AC3Header::kHeaderSizeBytes;
                    break;
                }
                // Parse the frame header.
                if (!mHeader.writeByte(buffer[bytesConsumed++])) {
                    continue;
                }
                if (mHeader.isFrameComplete() && mBytesInBuffer > 0) {
                    // If a frame is complete, notify that a frame is available and return
                    // immediately to prevent concatenating bytes from the next frame onto
                    // the current one.
                    mFrameComplete = true;
                    notifyFrameAvailable();

                    return bytesConsumed;
                }
            }
            if (bytesConsumed == bytes) {
                return bytesConsumed;
            }
        } else {
            const unsigned int bytesToWrite =
                std::min(mFrameBytesRemaining, (bytes - bytesConsumed));
            if (bytesToWrite == 0) {
                return bytesConsumed;
            }
            std::memcpy(&mBuffer[mBytesInBuffer], &buffer[bytesConsumed], bytesToWrite);
            mBytesInBuffer += bytesToWrite;
            mFrameBytesRemaining -= bytesToWrite;
            bytesConsumed += bytesToWrite;
            if (mFrameBytesRemaining == 0) {
                mIsScanning = true;
                mDuration = mHeader.getDuration();
                mTimestamp = timestamp;
                mHeader.reset();
                return bytesConsumed;
            }
        }
    }
    return 0;
}
}  // namespace dolby
