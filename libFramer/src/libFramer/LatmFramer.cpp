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

#include "LatmFramer.hpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <sstream>

#ifdef EXTRA_DEBUG
#include <iostream>
#define DebugLog(x) std::cout << "[LatmFramer]: " x << std::endl
#else
#define DebugLog(x)         \
    do { /* no debugging */ \
    } while (0)
#endif

#define AOT_NONE 0
#define AOT_LC   2
#define AOT_SBR  5
#define AOT_PS   29
#define AOT_USAC 42

namespace dolby
{

static const unsigned int FrequencyTable[] = {96000, 88200, 64000, 48000, 44100, 32000,
                                              24000, 22050, 16000, 12000, 11025, 8000,
                                              7350,  0,     0,     0
                                             };

struct _io {
    int nbits;
    uint32_t buf;
    uint8_t* data;
    unsigned int data_len;
    unsigned int offset;
};
typedef struct _io* io_t;

static void src_set(io_t h, const uint8_t* data, unsigned int data_len);
static uint8_t src_read_u8(io_t h);
static uint32_t src_read_bits(io_t h, int nbits);
static void src_skip_bits(io_t h, int nbits);
static bool parseASC(io_t src, int& object_type, int& sampleRate, int& channelConfig);
static bool parsePCE(io_t src);
static void fillBuffer(struct _io* src, int nBytes, unsigned char* buf);

LatmFramer::LatmFramer()
    : Framer()
{
    mHaveConfig = false;
    mObjectType = AOT_NONE;
    mSampleRate = 0;
    mChannelConfig = 0;
    mNumSubFrames = 0;
    mOffsetInBuffer = 0;
    // FIXME: this could be different and should be checked when the stream is parsed
    mDuration = 1024;
    mPayloadBuffer = nullptr;
    mPayloadLength = 0;
}

LatmFramer::~LatmFramer() {}

void LatmFramer::reset()
{
    Framer::reset();
    mHaveConfig = false;
    mObjectType = AOT_NONE;
    mSampleRate = 0;
    mChannelConfig = 0;
    mNumSubFrames = 0;
    mOffsetInBuffer = 0;
    mPayloadBuffer = nullptr;
    mPayloadLength = 0;
}

void LatmFramer::readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                           unsigned int& duration)
{
    buffer = mPayloadBuffer;
    bytes = mPayloadLength;
    ts = mTimestamp;
    duration = mDuration;
}

void LatmFramer::releaseFrame()
{
    mBytesInBuffer -= mPayloadLength;
    mPayloadLength = 0;
    notifySpaceAvailable();
}

unsigned int LatmFramer::write(const unsigned char* buffer, unsigned int size,
                               long long timestamp)
{
    mTimestamp = timestamp;
    DebugLog( << "LatmFramer::onMedia()");

    const int bytesToConsume =
        std::min(size, static_cast<unsigned int>(mBuffer.size() - mOffsetInBuffer));
    memcpy(&mBuffer[mOffsetInBuffer], buffer, bytesToConsume);
    mBytesInBuffer += bytesToConsume;

    while (mBytesInBuffer > 0) {
        struct _io io;
        io_t src = &io;

        src_set(src, buffer, size);

        bool useSameStreamMux = src_read_bits(src, 1) != 0;
        if (useSameStreamMux && !mHaveConfig) {
            DebugLog( << "skipping until we receive a frame with new StreamMuxConfig");
            return bytesToConsume;
        }

        if (!useSameStreamMux) {
            bool ok = parseStreamMuxConfig(src);
            if (!ok)
                return bytesToConsume;
            // parse the streamMuxConfig
            mHaveConfig = true;
        }

        // decode the frames!
        for (int i = 0; i < mNumSubFrames; i++) {
            mPayloadLength = 0;
            int tmp;
            do {
                tmp = src_read_bits(src, 8);
                mPayloadLength += tmp;
            } while (tmp == 255);

            assert(mPayloadLength <= src->data_len - src->offset);
            if (mPayloadLength > src->data_len - src->offset) {
                DebugLog( << "invalid payload length");
                return bytesToConsume;
            }

            // re-align frame
            if (src->nbits != 0)
                fillBuffer(src, mPayloadLength, mPayloadBuffer = &mBuffer[0]);
            else
                mPayloadBuffer = src->data + src->offset;

            notifyFrameAvailable();
        }
    }

    return bytesToConsume;
}

void LatmFramer::drain()
{
    if (mBytesInBuffer)
        notifyDrain();
}

bool LatmFramer::parseStreamMuxConfig(io_t src)
{
    DebugLog( << "parsing StreamMuxConfig");

    int muxVersion = src_read_bits(src, 1);
    if (muxVersion != 0) {
        DebugLog( << "unsupported StreamMux version");
        return false;
    }
    bool haveSameTiming = src_read_bits(src, 1) != 0;
    int numSubFrames = 1 + src_read_bits(src, 6);
    int numPrograms = 1 + src_read_bits(src, 4);
    int numLayers = 1 + src_read_bits(src, 3);

    if (!haveSameTiming) {
        DebugLog( << "unsupported timing information");
        return false;
    }
    if (numPrograms != 1) {
        DebugLog( << "too many programs");
        return false;
    }
    if (numLayers != 1) {
        DebugLog( << "too many layers");
        return false;
    }

    assert(src->nbits == 0);
    unsigned int ascStart = src->offset;

    int objectType;
    int sampleRate;
    int channelConfig;
    bool ok = parseASC(src, objectType, sampleRate, channelConfig);
    if (!ok) {
        DebugLog( << "unable to parse ASC");
        return false;
    }

    DebugLog( << "objectType=" << objectType << ", sampleRate=" << sampleRate
              << ", channelConfig=" << channelConfig);

    // align bits on byte boundary
    src_skip_bits(src, src->nbits & 7);

    unsigned int ascEnd = src->offset;

    int frameLengthType = src_read_bits(src, 3);
    if (frameLengthType == 0) {
        /* int latmBufferFullness = */ src_read_bits(src, 8);
    } else if (frameLengthType == 1) {
        /* frameLength = */ src_read_bits(src, 9);
    } else if (frameLengthType == 3 || frameLengthType == 4 || frameLengthType == 5) {
        /* celpFrameLengthTableIndex = */ src_read_bits(src, 6);
    } else if (frameLengthType == 6 || frameLengthType == 7) {
        /* hvxcFrameLengthTableIndex = */ src_read_bits(src, 1);
    }

    bool otherDataPresent = src_read_bits(src, 1) != 0;
    if (otherDataPresent) {
        int tmp;
        do {
            tmp = src_read_bits(src, 1);
            src_read_bits(src, 8);
        } while (tmp != 0);
    }

    bool crcCheckPresent = src_read_bits(src, 1) != 0;
    if (crcCheckPresent)
        src_skip_bits(src, 8);

    mDsi = std::string((char*)&src->data[ascStart], ascEnd - ascStart);

    if (objectType != mObjectType || sampleRate != mSampleRate || channelConfig != mChannelConfig ||
        numSubFrames != mNumSubFrames) {
        mObjectType = objectType;
        mSampleRate = sampleRate;
        mChannelConfig = channelConfig;
        mNumSubFrames = numSubFrames;
    }

    return true;
}

static bool parseASC(io_t src, int& object_type, int& sampleRate, int& channelConfig)
{
    object_type = src_read_bits(src, 5);
    if (object_type == 31)
        object_type = 32 + src_read_bits(src, 6);

    int sample_rate = 0;
    int frequency_index = src_read_bits(src, 4);
    if (frequency_index == 15)
        sample_rate = src_read_bits(src, 24);
    else if (frequency_index >= 0 && frequency_index < 15)
        sample_rate = FrequencyTable[frequency_index];
    int channel_configuration = src_read_bits(src, 4);
#if 0
    int extension_object_type = AOT_NONE;
#endif
    if (object_type == AOT_SBR || object_type == AOT_PS) {
        frequency_index = src_read_bits(src, 4);
        if (frequency_index == 15)
            sample_rate = src_read_bits(src, 24);
        else if (frequency_index >= 0 && frequency_index < 15)
            sample_rate = FrequencyTable[frequency_index];
#if 0
        extension_object_type = object_type;
#endif
        object_type = src_read_bits(src, 4);
    }
    if (object_type != AOT_LC && object_type != AOT_SBR && object_type != AOT_PS &&
        object_type != AOT_USAC) {
        DebugLog( << "unsupported core codec: " << object_type);
        return false;
    }
    // parse GASConfig
    /* int frame_length_flag = */ src_read_bits(src, 1);
    int depends_on_core_coder = src_read_bits(src, 1);
    if (depends_on_core_coder != 0) /* core_code_delay = */
        src_read_bits(src, 14);
    int extension_flag = src_read_bits(src, 1);

    if (channel_configuration == 0) {
        bool ok = parsePCE(src);
        if (!ok) {
            DebugLog( << "failed to parse PCE");
            return false;
        }
    }

    if (extension_flag != 0) {
        /* extension_flag_3 = */ src_read_bits(src, 1);
    }

    sampleRate = sample_rate;
    channelConfig = channel_configuration;

    return true;
}

static bool parsePCE(io_t src)
{
    int element_instance_tag = src_read_bits(src, 4);

    int objectType = src_read_bits(src, 2);
    int sampling_freq_index = src_read_bits(src, 4);

    int num_front = src_read_bits(src, 4);
    int num_side = src_read_bits(src, 4);
    int num_back = src_read_bits(src, 4);
    int num_lfe = src_read_bits(src, 2);
    int num_assoc_data = src_read_bits(src, 3);
    int num_cc = src_read_bits(src, 4);

    DebugLog( << "element instance tag: " << element_instance_tag);
    DebugLog( << "object type: " << objectType);
    DebugLog( << "sampling_index: " << sampling_freq_index);
    DebugLog( << "sampling frequency: " << FrequencyTable[sampling_freq_index]);
    DebugLog( << "num_front: " << num_front);
    DebugLog( << "num_side: " << num_side);
    DebugLog( << "num_back: " << num_back);
    DebugLog( << "num_lfe: " << num_lfe);
    DebugLog( << "num_assoc_data: " << num_assoc_data);
    DebugLog( << "num_cc: " << num_cc);

    // Remove compiler warnings.
    (void)element_instance_tag;
    (void)objectType;
    (void)sampling_freq_index;

    if (src_read_bits(src, 1)) {
        int mono_mixdown_tag = src_read_bits(src, 4);
        DebugLog( << "mono mixdown tag: " << mono_mixdown_tag);
        (void)mono_mixdown_tag;
    }
    if (src_read_bits(src, 1)) {
        int stereo_mixdown_tag = src_read_bits(src, 4);
        DebugLog( << "stereo mixdown tag: " << stereo_mixdown_tag);
        (void)stereo_mixdown_tag;
    }
    if (src_read_bits(src, 1)) {
        int mixdown_coeff_index = src_read_bits(src, 2);
        int pseudo_surround_flag = src_read_bits(src, 1);
        DebugLog( << "mixdown_coeff_index: " << mixdown_coeff_index);
        DebugLog( << "pseudo_surround_flag: " << pseudo_surround_flag);
        (void)mixdown_coeff_index;
        (void)pseudo_surround_flag;
    }

    src_skip_bits(src, num_front * 5);
    src_skip_bits(src, num_side * 5);
    src_skip_bits(src, num_back * 5);
    src_skip_bits(src, num_lfe * 4);

    src_skip_bits(src, num_assoc_data * 4);
    src_skip_bits(src, num_cc * 5);

    /* align bits on byte boundary */
    int n = (-src->nbits) & 7;
    DebugLog( << "flushing " << n << " bits");
    src_skip_bits(src, n);

    /* comment field */
    int l = src_read_u8(src);
    src_skip_bits(src, 8 * l);
    DebugLog( << "length of comment field: " << l);

    return true;
}

static void fillBuffer(struct _io* src, int nBytes, unsigned char* buf)
{
    while (nBytes-- > 0)
        *buf++ = (unsigned char)src_read_bits(src, 8);
}

static void src_set(io_t h, const uint8_t* data, unsigned int data_len)
{
    h->nbits = h->buf = 0;
    h->data = const_cast<uint8_t*>(data);
    h->data_len = data_len;
    h->offset = 0;
}

static uint8_t src_read_u8(io_t h)
{
    if (h->offset >= h->data_len)
        return 0;
    return h->data[h->offset++];
}

static uint32_t src_read_bits(io_t h, int nbits)
{
    while (h->nbits < nbits) {
        uint8_t v = src_read_u8(h);
        h->buf <<= 8;
        h->buf |= v;
        h->nbits += 8;
    }

    int sh = h->nbits - nbits;
    int mask = (1 << nbits) - 1;
    uint32_t v = (h->buf >> sh) & mask;
    h->nbits -= nbits;

    return v;
}

static void src_skip_bits(io_t h, int nbits)
{
    (void)src_read_bits(h, nbits);
}
}  // namespace dolby
