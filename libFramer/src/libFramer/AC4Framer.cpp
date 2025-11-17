/******************************************************************************
 * This program is protected under international and U.S. copyright laws as
 * an unpublished work. This program is confidential and proprietary to the
 * copyright owners. Reproduction or disclosure, in whole or in part, or the
 * production of derivative works therefrom without the express permission of
 * the copyright owners is prohibited.
 *
 *                  Copyright (C) 2018-2021 by Dolby Laboratories.
 *                            All rights reserved.
 ******************************************************************************/

#include "AC4Framer.hpp"

#include <cassert>
#include <cstdint>
#include <cstring>

#include "ac4toc_reader.h"

//#define EXTRA_DEBUG
#ifdef EXTRA_DEBUG
#include <iostream>
#define DebugLog(x) std::cout << "[Ac4Framer]: " x << std::endl
#else
#define DebugLog(x) \
    do {            \
    } while (0)
#endif

namespace dolby
{

#define AC4_TIMESCALE 48000
#ifndef AC4DEC_RAW_FRAMER_FRAMELEN_TYPICAL
#define AC4DEC_RAW_FRAMER_FRAMELEN_TYPICAL 16384 /* in bytes (16 kB) */
#endif
#define MAX_AC4_FRAME_LENGTH AC4DEC_RAW_FRAMER_FRAMELEN_TYPICAL
#define BUFFERSIZE           (MAX_AC4_FRAME_LENGTH * 2)  // big enough to hold 2 typical sized ac4 frames

AC4Framer::AC4Framer()
    : Framer()
    , mTocReader(nullptr)
    , mTocReaderMemory(nullptr)
    , mSegmentNumber(0)
{
    open();
}

AC4Framer::~AC4Framer()
{
    close();
}

void AC4Framer::open()
{
    mBuffer.resize(BUFFERSIZE, 0);
    mOffsetInBuffer = 0;
    mFrameSizeInBytes = 0;
    mDuration = 0;

    size_t tocReaderSize;
    ac4toc_reader_config_t config;
    // FIXME: what is a reasonable value? The api does not give guidance. Talk to AC4 decoder team.
    config.num_bytes_previous_frame = 2048;
    ::ac4toc_reader_query_mem(&tocReaderSize, &config);
    mTocReaderMemory = new unsigned char[tocReaderSize];
    ::ac4toc_reader_open((ac4toc_reader_handle*)&mTocReader, mTocReaderMemory, &config);
}

void AC4Framer::close()
{
    assert(mTocReader != nullptr);
    ::ac4toc_reader_close((ac4toc_reader_handle)mTocReader);
    delete[] mTocReaderMemory;
}

void AC4Framer::reset()
{
    Framer::reset();
    close();
    open();
}

static uint16_t readWord(unsigned char* buffer)
{
    return static_cast<uint16_t>(buffer[0] << 8) | (buffer[1] & 0xff);
}

/**
 * @brief Fractional division of two 32 bit integer values.
 *
 * @return 0 in case of success, 1 in case of a division by zero.
 */
static inline unsigned int divide_into_fractional_unsigned_32(
    unsigned long long numerator /**< [in] 64 bit integer numerator. */
    ,
    unsigned long denominator /**< [in] 32 bit integer denominator. */
    ,
    unsigned int n_bits_fraction /**< [in] Number of bits used for fractional part (<= 32). */
    ,
    unsigned long* p_result_integer /**< [out] 32 bit integer part of the result. */
    ,
    unsigned long* p_result_fraction /**< [out] 32 bit fractional part of the result. */
)
{
    const unsigned long long shift_mask = (1ULL << n_bits_fraction) - 1;
    unsigned long long intermediate_result;

    if (0 == denominator) {
        return 1; /* division by zero */
    }

    /* calculating 64 bit intermediate result */
    intermediate_result = (numerator << n_bits_fraction) / denominator;

    /* get the integer part (64 - n_bits_fraction) bits */
    *p_result_integer = (unsigned long)(intermediate_result >> n_bits_fraction);

#define LONG_BITS 32
    /* mask out integer part and align to 32 bit fractional */
    *p_result_fraction = (unsigned long)(intermediate_result & shift_mask)
                         << (LONG_BITS - n_bits_fraction);

    return 0;
}

/**
 * @brief External frame length per frame rate index
 *
 * This table contains the external frame length used to calculate the frame duration
 * for each frame rate index.
 * The original values are multiplied by 5 in order to obtain integer values.
 */
#define NUM_VIDEO_FRAME_RATES 16
static const unsigned short int external_frame_length[NUM_VIDEO_FRAME_RATES] = {
    10010, 10000, 9600, 8008, 8000, 5005, 5000, 4800, 4004, 4000, 2400, 2002, 2000, 10240, 0, 0
};

unsigned int get_duration_timescale(unsigned long timescale, unsigned long sample_rate,
                                    unsigned int frame_rate_index, unsigned long* p_duration_ts,
                                    unsigned long* p_duration_ts_frac)
{
#define EXT_FRAME_RATES_SCALE_FACTOR 5
    /**
     * @brief Scalefactor for fractional part of frame duration (in units of timescale)
     */
#define AC4DEC_DURATION_TS_SCALE_FACTOR 24

    return divide_into_fractional_unsigned_32(
               (unsigned long long)timescale * external_frame_length[frame_rate_index],
               sample_rate * EXT_FRAME_RATES_SCALE_FACTOR, AC4DEC_DURATION_TS_SCALE_FACTOR, p_duration_ts,
               p_duration_ts_frac);
}

/*
 * Calculates the frame duration in ticks per second based on the time scale.
 */
unsigned long ac4dec_framer_calculate_duration(unsigned int fs_index, unsigned int frame_rate_index,
        unsigned long time_scale)
{
    unsigned long duration_ts;
    unsigned long duration_ts_frac;

    get_duration_timescale(time_scale, (0 == fs_index) ? 44100 : 48000, frame_rate_index,
                           &duration_ts, &duration_ts_frac);

    return duration_ts;
}

void AC4Framer::readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                          unsigned int& duration)
{
    buffer = nullptr;
    bytes = 0u;
    ts = 0LL;
    duration = 0u;
    if (mFrameComplete) {
        buffer = mBuffer.data() + mOffsetInBuffer;
        bytes = mFrameSizeInBytes;
        ts = mTimestamp;
        duration = mDuration;
    }
}

void AC4Framer::releaseFrame()
{
    mOffsetInBuffer += mFrameSizeInBytes;
    mBytesInBuffer -= mFrameSizeInBytes;
    mFrameSizeInBytes = 0;
    mFrameComplete = false;
    notifySpaceAvailable();
}

unsigned int AC4Framer::write(const unsigned char* buffer, unsigned int bytes,
                              long long timestamp)
{
    mTimestamp = timestamp;
    char* p1 = (char*)mBuffer.data();
    char* p2 = p1 + mOffsetInBuffer;

    if (mBytesInBuffer != 0 && mOffsetInBuffer != 0)
        ::memmove(p1, p2, mBytesInBuffer);

    unsigned int bufferAvail = BUFFERSIZE - mBytesInBuffer;
    unsigned int nBytes = bytes > bufferAvail ? bufferAvail : bytes;
    ::memcpy(p1 + mBytesInBuffer, buffer, nBytes);

    auto bytesCachedInBuffer = mBytesInBuffer + nBytes;
    auto offsetInBuffer = 0;

#define AC4_FRMSIZEWRDS 4
    // get sync
    while (true) {
        uint16_t syncwd = 0;
        while (bytesCachedInBuffer > 2 * AC4_FRMSIZEWRDS) {
            syncwd = readWord(mBuffer.data() + offsetInBuffer);
            if (syncwd == 0xac40 || syncwd == 0xac41)
                break;
            offsetInBuffer++;
            bytesCachedInBuffer--;
        }

        // offsetInBuffer now points to the start of the sync word

        // not enough data to read size out
        if (bytesCachedInBuffer < 2 * AC4_FRMSIZEWRDS) {
            mOffsetInBuffer = offsetInBuffer;
            mBytesInBuffer = bytesCachedInBuffer;
            return nBytes;
        }

        unsigned int index = offsetInBuffer + 2;
        mFrameSizeInBytes = readWord(mBuffer.data() + index);
        index += 2;
        unsigned int sizeHeaderBytes = 4;
        if ((uint16_t)mFrameSizeInBytes == 0xffff) {
            mFrameSizeInBytes =
                ((mBuffer[index] << 16) + (mBuffer[index + 1] << 8)) + mBuffer[index + 2];
            sizeHeaderBytes += 3;
        }

        mFrameSizeInBytes += sizeHeaderBytes;
        if (syncwd == 0xac41)
            mFrameSizeInBytes += 2;

        // not enough left in buffer to send out, need more data
        if (bytesCachedInBuffer < mFrameSizeInBytes) {
            mOffsetInBuffer = offsetInBuffer;
            mBytesInBuffer = bytesCachedInBuffer;
            return nBytes;
        }

        /* calculate frame duration */
        mDuration = 0;
        /* parse TOC */
        ac4toc_error_code err = ::ac4toc_reader_feed(
                                    (ac4toc_reader_handle)mTocReader, mBuffer.data() + offsetInBuffer + sizeHeaderBytes,
                                    mFrameSizeInBytes - sizeHeaderBytes, 1);  // must be 1!
        if (err != AC4TOC_OK) {
            DebugLog( << "unable to feed frame into toc reader");
            break;
        }
        ac4toc_t toc;
        err = ::ac4toc_reader_get_toc_info((ac4toc_reader_handle)mTocReader, &toc);
        if (err != AC4TOC_OK) {
            DebugLog( << "unable to get toc info");
            break;
        }

        mDuration =
            ac4dec_framer_calculate_duration(toc.fs_index, toc.frame_rate_index, AC4_TIMESCALE);

        auto bytesConsumed = std::min(mFrameSizeInBytes - mBytesInBuffer, nBytes);
        mOffsetInBuffer = offsetInBuffer;
        mBytesInBuffer += bytesConsumed;
        mFrameComplete = true;
        notifyFrameAvailable();
        return bytesConsumed;
    }
    mOffsetInBuffer = offsetInBuffer;
    mBytesInBuffer = bytesCachedInBuffer;
    return nBytes;
}

}  // namespace dolby
