/******************************************************************************
 *  This program is protected under international and U.S. copyright laws as
 *  an unpublished work. This program is confidential and proprietary to the
 *  copyright owners. Reproduction or disclosure, in whole or in part, or the
 *  production of derivative works therefrom without the express permission of
 *  the copyright owners is prohibited.
 *
 *                 Copyright (C) 2019-2021 by Dolby Laboratories,
 *                             All rights reserved.
 ******************************************************************************/
#include "LoasFramer.hpp"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <sstream>

#ifdef EXTRA_DEBUG
#include <iostream>
#define DebugLog(x) std::cout << "[LoasFramer]: " x << std::endl
#else
#define DebugLog(x)         \
    do { /* no debugging */ \
    } while (0)
#endif

#define BUFFER_SIZE         (7 * 6144 * 2 / 8) /* *2 so that we have enough to handle the LOAS markers */
#define HEAAC_MAX_FRAMESIZE 2048

static constexpr unsigned int MARKER_SIZE = 3;

namespace dolby
{

LoasFramer::LoasFramer()
    : Framer()
{
    mOffsetInBuffer = 0;
    mBuffer.resize(BUFFER_SIZE, 0);
    mPayloadBuffer = nullptr;
    mPayloadLength = 0;
}

LoasFramer::~LoasFramer() {}

void LoasFramer::reset()
{
    Framer::reset();
    mOffsetInBuffer = 0;
    mPayloadBuffer = nullptr;
    mPayloadLength = 0;
}

void LoasFramer::readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                           unsigned int& duration)
{
    buffer = mPayloadBuffer;
    bytes = mPayloadLength;
    ts = mTimestamp;
    duration = mDuration;
}

void LoasFramer::releaseFrame()
{
    mOffsetInBuffer += mPayloadLength;
    mBytesInBuffer -= mPayloadLength;
    mPayloadLength = 0;
    notifySpaceAvailable();
}

unsigned int LoasFramer::write(const unsigned char* buffer, unsigned int bytes,
                               long long timestamp)
{
    mTimestamp = timestamp;
    unsigned int bytesToCopy = mBytesInBuffer;
    unsigned int bytesToRead = BUFFER_SIZE - bytesToCopy;

    if (bytes > bytesToRead) {
        bytes = bytesToRead;
        DebugLog("Buffer overflow");
    }

    char* p1 = (char*)&mBuffer[0];
    char* p2 = p1 + mOffsetInBuffer;

    if (bytesToCopy != 0)
        ::memmove(p1, p2, bytesToCopy);
    ::memmove(&mBuffer[bytesToCopy], buffer, bytes);

    mBytesInBuffer = bytesToCopy + bytes;
    mOffsetInBuffer = 0;

    while (mBytesInBuffer > 0) {
        if (mBytesInBuffer < MARKER_SIZE)
            return bytes;

        unsigned int offset = 0;

        // find start marker (0x2b7 in top 11 bits)
        unsigned int marker = 0xffffffff;
        while (offset < mBytesInBuffer && (marker & 0x00ffe000) != 0x0056e000)
            marker = (marker << 8) | mBuffer[mOffsetInBuffer + offset++];
        offset -= MARKER_SIZE;

        if ((marker & 0xffe000) != 0x56e000) {
            DebugLog( << "couldn't find start marker");
            mBytesInBuffer -= offset;
            mOffsetInBuffer += offset;
            return bytes;
        }

        mOffsetInBuffer += offset;
        mBytesInBuffer -= offset;

        mPayloadLength = marker & 0x1fff;
        DebugLog( << "Frame Size = " << mPayloadLength);

        if (MARKER_SIZE + mPayloadLength > mBytesInBuffer) {
            DebugLog( << "not enough bytes in buffer");
            return bytes;
        }

        // Note: we send the frame with the LOAS sync header since the MSF node understands and
        // EXPECTS it

        mPayloadBuffer = mBuffer.data() + mOffsetInBuffer;
        mPayloadLength += MARKER_SIZE;
        notifyFrameAvailable();

        DebugLog( << "mBytesInBuffer = " << mBytesInBuffer);
        DebugLog( << "mOffsetInBuffer = " << mOffsetInBuffer);
    }

    return bytes;
}

void LoasFramer::drain()
{
    if (mBytesInBuffer)
        notifyDrain();
}

}  // namespace dolby
