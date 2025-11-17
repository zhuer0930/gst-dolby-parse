/******************************************************************************
 *  This program is protected under international and U.S. copyright laws as
 *  an unpublished work. This program is confidential and proprietary to the
 *  copyright owners. Reproduction or disclosure, in whole or in part, or the
 *  production of derivative works therefrom without the express permission of
 *  the copyright owners is prohibited.
 *
 *                 Copyright (C) 2021 by Dolby Laboratories,
 *                             All rights reserved.
 ******************************************************************************/

#include "AdtsFramer.hpp"

#include <cstring>

// Maximum bit reservoir for 2 frame of maximum HE-AAC frame size
#define MAX_BUFFER_SIZE (7 * 6144 * 2 / 8)

// ADTS syncword bitmask
static constexpr uint16_t ADTS_SYNCWORD_MASK = 0xFFF0;
// ADTS syncword value
static constexpr uint16_t ADTS_SYNCWORD_VALUE = 0xFFF0;
// ADTS syncword size in bytes
static constexpr uint16_t ADTS_SYNC_SIZE = 3;

namespace dolby
{

AdtsFramer::AdtsFramer()
    : Framer()
    , mAdtsFrame(nullptr)
    , mAdtsFrameLength(0)
    , mBufferWritePos(0)
{
    // Number of samples within single ADTS frame is fixed. ISO/IEC 13818-7 chapter 8.2.3
    mDuration = 1024;
    mBuffer.resize(MAX_BUFFER_SIZE);
}

AdtsFramer::~AdtsFramer() {}

unsigned int AdtsFramer::write(const unsigned char* buffer, unsigned int bytes,
                               long long timestamp)
{
    unsigned int bytesConsumed = 0;
    unsigned int freeSpaceBytes = static_cast<unsigned int>(mBuffer.size()) - mBytesInBuffer;

    mTimestamp = timestamp;
    bytesConsumed = (bytes > freeSpaceBytes) ? freeSpaceBytes : bytes;

    if (mBytesInBuffer > 0) {
        // Move unconsumed part of frame at the beginning of mBuffer to allow concatenating
        // remaining data
        std::memmove(&mBuffer[0], &mBuffer[mBufferWritePos], mBytesInBuffer);
    }
    std::memcpy(&mBuffer[mBytesInBuffer], buffer, bytesConsumed);

    mBytesInBuffer += bytesConsumed;
    mBufferWritePos = 0;

    while (mBytesInBuffer) {
        unsigned int offset = 0;

        if (mBytesInBuffer < ADTS_SYNC_SIZE) {
            return bytesConsumed;
        }

        // Find syncword (0xFFF in top 12 bits) that is a part of ADTS fixed header
        while (offset < mBytesInBuffer) {
            uint16_t word = static_cast<uint16_t>(mBuffer[mBufferWritePos + offset] << 8) |
                            mBuffer[mBufferWritePos + offset + 1];
            if ((word & ADTS_SYNCWORD_MASK) == ADTS_SYNCWORD_VALUE) {
                // syncword sequence found in mBuffer
                break;
            }
            offset++;
        }

        mBytesInBuffer -= offset;
        mBufferWritePos += offset;

        if (offset >= mBytesInBuffer) {
            // syncword not found in mBuffer
            return bytesConsumed;
        }

        mAdtsFrame = &mBuffer[mBufferWritePos];

        // Extract ADTS frame length (bit position 30 from beginning of frame, 13 bits long) to
        // mADTSFrameLength
        unsigned int len = (static_cast<unsigned int>(mAdtsFrame[5]) & 0xE0) >> 5;
        len |= static_cast<unsigned int>(mAdtsFrame[4]) << 3;
        len |= (static_cast<unsigned int>(mAdtsFrame[3]) & 0x3) << 11;
        mAdtsFrameLength = len;
        if (mAdtsFrameLength > mBytesInBuffer) {
            // Not enough space in mBuffer to consume whole frame
            return bytesConsumed;
        }
        notifyFrameAvailable();
    }
    return bytesConsumed;
}

void AdtsFramer::drain()
{
    if (mBytesInBuffer > 0) {
        notifyDrain();
    }
}

void AdtsFramer::readFrame(const unsigned char*& buffer, unsigned& bytes, long long& timestamp,
                           unsigned int& duration)
{
    timestamp = mTimestamp;
    buffer = mAdtsFrame;
    bytes = mAdtsFrameLength;
    duration = mDuration;
}

void AdtsFramer::releaseFrame()
{
    mBufferWritePos += mAdtsFrameLength;
    mBytesInBuffer -= mAdtsFrameLength;
    mAdtsFrameLength = 0;
    notifySpaceAvailable();
}

void AdtsFramer::reset()
{
    Framer::reset();

    mAdtsFrame = nullptr;
    mAdtsFrameLength = 0;
    mBufferWritePos = 0;
}

}  // namespace dolby
