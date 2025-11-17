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

#include "MATFramer.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>

// Dolby Metadata-Enhanced Audio Transmission 2.2.1 Specification (7 August 2020)
// "Dolby MAT transport stream" Section 5.
static constexpr auto kSyncWordByteZero = 0x07;
static constexpr auto kSyncWordByteOne = 0x9E;
// The following lengths and sizes are in bytes
static constexpr auto kSyncWordLength = 2u;
static constexpr auto kSyncChunkSize = kSyncWordLength;
static constexpr auto kMetadataPayloadLengthMax = 2u * 30720u;
static constexpr auto kMetadataPayloadChunkSizeMax = 2u + kMetadataPayloadLengthMax + 2u;
static constexpr auto kTopOfChannelsLengthMax = 2u * 30720u;
static constexpr auto kTopOfChannelsChunkSizeMax = 2u + kTopOfChannelsLengthMax + 2u;
static constexpr auto kBottomOfChannelsLengthMax = 2u * 30720u;
static constexpr auto kBottomOfChannelsChunkSizeMax = 2u + kBottomOfChannelsLengthMax + 2u;
static constexpr auto kTransportFrameSizeMax = kSyncChunkSize + kMetadataPayloadChunkSizeMax +
        kTopOfChannelsChunkSizeMax +
        kBottomOfChannelsChunkSizeMax;

static constexpr auto k48kHzFullBandwithSamplesPerFrame = 960u;
namespace dolby
{

MATFramer::MATFramer()
{
    mBuffer.resize(kTransportFrameSizeMax, 0);
}

void MATFramer::readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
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

void MATFramer::releaseFrame()
{
    mFrameComplete = false;
    mSyncWordFound = false;
    mBytesInBuffer = 0;
    mBufferWritePos = 0;
    std::fill(mBuffer.begin(), mBuffer.end(), 0);
    mMetadata.reset();
    mTopOfChannels.reset();
    mBottomOfChannels.reset();
    notifySpaceAvailable();
}

void MATFramer::drain()
{
    if (mBytesInBuffer) {
        // Provide all remaining bytes without requiring further incoming writes.
        mFrameComplete = true;
        notifyDrain();
    }
}

unsigned int MATFramer::write(const unsigned char* buffer, unsigned int bytes,
                              long long timestamp)
{
    mTimestamp = timestamp;
    uint32_t cursor = 0;

    findSyncWord(buffer, bytes, cursor);
    scanChunk(buffer, bytes, mMetadata, cursor);
    scanChunk(buffer, bytes, mTopOfChannels, cursor);
    scanChunk(buffer, bytes, mBottomOfChannels, cursor);

    if (mBottomOfChannels.isComplete()) {
        mFrameComplete = true;
        mBytesInBuffer = mBufferWritePos;
        mDuration = k48kHzFullBandwithSamplesPerFrame;  // TODO: parse.
        notifyFrameAvailable();
    }

    return cursor;
}

void MATFramer::findSyncWord(const unsigned char* buffer, const unsigned int bytes,
                             uint32_t& cursor)
{
    // Scan until sync word cached
    while (!mSyncWordFound && cursor < bytes) {
        // Scan until (possible) first byte of sync word found
        while (mBuffer[0] != kSyncWordByteZero && cursor < bytes) {
            if (buffer[cursor] == kSyncWordByteZero) {
                mBuffer[0] = kSyncWordByteZero;
                mBufferWritePos++;
            }
            cursor++;
        }

        // If possible first byte of sync word found, next sync word byte must be kSyncWordByteOne,
        // otherwise, reset and continue scanning.
        while (mBuffer[0] == kSyncWordByteZero && mBuffer[1] != kSyncWordByteOne &&
               cursor < bytes) {
            if (buffer[cursor] != kSyncWordByteOne) {
                // mBuffer[0] isn't the first byte of a sync word. Reset.
                mBuffer[0] = 0;
                mBufferWritePos = 0;
            } else {
                mBuffer[1] = kSyncWordByteOne;
                mBufferWritePos++;
                mSyncWordFound = true;
            }
            cursor++;
        }
    }
}

void MATFramer::scanChunk(const unsigned char* buffer, const unsigned int bytes, Chunk& chunk,
                          uint32_t& cursor)
{
    if (!chunk.isComplete()) {
        while (!chunk.isLengthScanned() && cursor < bytes) {
            chunk.writeLengthByte(buffer[cursor]);
            mBuffer[mBufferWritePos] = buffer[cursor];
            cursor++;
            mBufferWritePos++;
        }
        if (chunk.isLengthScanned()) {
            auto copyCount = std::min(static_cast<int>(bytes) - static_cast<int>(cursor),
                                      chunk.getNumBytesRemaining());
            memcpy(&mBuffer[mBufferWritePos], buffer + cursor, copyCount);
            chunk.incrementPayloadBytes(copyCount);
            mBufferWritePos += copyCount;
            cursor += copyCount;
        }
    }
}

}  // namespace dolby