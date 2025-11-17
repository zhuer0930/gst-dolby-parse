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

#include <cstdint>
#include <libFramer/ParsingHelpers.hpp>
#include <vector>

#define AC3_NUM_SAMPLE_RATE_TABLE_ENTRIES 3
#define AC3_NUM_FRAME_SIZE_TABLE_ENTRIES  38

namespace dolby
{

class AC3Header::Impl
{
public:
    Impl()
        : mHeader(kHeaderSizeBytes)
        , mPrevSyncFrameType(SyncFrameType::SYNCFRAME_UNDEFINED)
        , mStreamType(StreamType::STREAMTYPE_UNDEFINED)
        , mFrameSizeBytes(0)
        , mBytesWritten(0)
        , mSampleRate(0)
        , mSamples(0)
        , mFrameComplete(false) {}

    bool parseHeader();
    bool isSyncWordValid() const;

    std::vector<unsigned char> mHeader;
    SyncFrameType mPrevSyncFrameType;
    StreamType mStreamType;
    unsigned int mFrameSizeBytes;
    unsigned int mBytesWritten;
    unsigned int mSampleRate;
    unsigned int mSamples;
    bool mFrameComplete;

    // frame sizes from AC3 spec table 5.13
    static const uint16_t kAC3FrameSizeTable[AC3_NUM_FRAME_SIZE_TABLE_ENTRIES]
    [AC3_NUM_SAMPLE_RATE_TABLE_ENTRIES];
    // sample rates from table 5.6 (ref: Section 5.4.1.3 in ATSC A/52:2012)
    static const uint32_t kAC3SampleRateTable[4];
    // reduced sample rates from table E2.3 (ref: Section 2.3.1.5 in ATSC A/52:2012)
    static const uint32_t kEAC3ReducedSampleRateTable[4];
};

// Minimum number of header bytes required to extract framesize.
const unsigned int AC3Header::kHeaderSizeBytes = 20;  // sizeof(kSyncWord) + 4

const unsigned char AC3Header::kSyncWord[] = {0x0B, 0x77};

// Table contains number of 16-bit words in an AC3 frame.
// From AC3 spec table 5.13
const uint16_t AC3Header::Impl::kAC3FrameSizeTable
[AC3_NUM_FRAME_SIZE_TABLE_ENTRIES][AC3_NUM_SAMPLE_RATE_TABLE_ENTRIES] = {
    {64, 69, 96},       {64, 70, 96},       {80, 87, 120},      {80, 88, 120},
    {96, 104, 144},     {96, 105, 144},     {112, 121, 168},    {112, 122, 168},
    {128, 139, 192},    {128, 140, 192},    {160, 174, 240},    {160, 175, 240},
    {192, 208, 288},    {192, 209, 288},    {224, 243, 336},    {224, 244, 336},
    {256, 278, 384},    {256, 279, 384},    {320, 348, 480},    {320, 349, 480},
    {384, 417, 576},    {384, 418, 576},    {448, 487, 672},    {448, 488, 672},
    {512, 557, 768},    {512, 558, 768},    {640, 696, 960},    {640, 697, 960},
    {768, 835, 1152},   {768, 836, 1152},   {896, 975, 1344},   {896, 976, 1344},
    {1024, 1114, 1536}, {1024, 1115, 1536}, {1152, 1253, 1728}, {1152, 1254, 1728},
    {1280, 1393, 1920}, {1280, 1394, 1920}
};

// Sample rate code table (ref: Section 5.4.1.3 in ATSC A/52:2012)
const uint32_t AC3Header::Impl::kAC3SampleRateTable[4] = {48000, 44100, 32000, 0};

// Reduced sample rate code table (ref: Section 2.3.1.5 in ATSC A/52:2012)
const uint32_t AC3Header::Impl::kEAC3ReducedSampleRateTable[4] = {24000, 22050, 16000, 0};

AC3Header::AC3Header()
    : mImpl(nullptr)
{
    mImpl.reset(new Impl());
}

AC3Header::~AC3Header() {}

unsigned int AC3Header::getFrameSizeBytes() const
{
    return mImpl->mFrameSizeBytes;
}

unsigned int AC3Header::getSampleRate() const
{
    return mImpl->mSampleRate;
}

unsigned int AC3Header::getDuration() const
{
    return mImpl->mSamples;
}

bool AC3Header::isComplete() const
{
    return mImpl->mHeader.size() == mImpl->mBytesWritten;
}

bool AC3Header::isFrameComplete() const
{
    return mImpl->mFrameComplete;
}

bool AC3Header::writeByte(unsigned char byte)
{
    if (mImpl->mBytesWritten >= mImpl->mHeader.size()) {
        return false;
    }

    if (mImpl->mBytesWritten < sizeof(kSyncWord) && byte != kSyncWord[0] && byte != kSyncWord[1]) {
        reset();
        return false;
    }

    mImpl->mHeader[mImpl->mBytesWritten++] = byte;
    if (mImpl->mBytesWritten == sizeof(kSyncWord) && !mImpl->isSyncWordValid()) {
        reset();
        return false;
    }
    if (mImpl->mBytesWritten == mImpl->mHeader.size()) {
        return mImpl->parseHeader();
    }

    return false;
}

void AC3Header::reset()
{
    mImpl->mFrameSizeBytes = 0;
    mImpl->mBytesWritten = 0;
    mImpl->mFrameComplete = false;
}

const unsigned char* AC3Header::getHeader() const
{
    return mImpl->mHeader.data();
}

bool AC3Header::hasSubstreams() const
{
    return mImpl->mStreamType > AC3Header::StreamType::STREAMTYPE_UNDEFINED &&
           mImpl->mStreamType < AC3Header::StreamType::STREAMTYPE_RESERVED;
}

bool AC3Header::Impl::isSyncWordValid() const
{
    if ((mHeader[0] == kSyncWord[0] && mHeader[1] == kSyncWord[1]) ||
        (mHeader[0] == kSyncWord[1] && mHeader[1] == kSyncWord[0])) {
        return true;
    }
    return false;
}

bool AC3Header::Impl::parseHeader()
{
    const bool littleEndian = (mHeader[0] == kSyncWord[1] && mHeader[1] == kSyncWord[0]);

    // Use bsid to determine whether stream is AC3 or EAC3.
    const unsigned char bsidByte = littleEndian ? mHeader[4] : mHeader[5];
    const uint8_t bsid = bsidByte >> 3;

    // From AC3 A/52 spec, Annex E, 2.3.1.6 :
    // Decoders compliant with this Annex shall mute if the value of bsid is 9, 10, or greater than
    // 16, and shall decode and reproduce audio if the value of bsid is 0 – 8, or 11 – 16.
    if (bsid > 16 || bsid == 9 || bsid == 10) {
        return false;
    }
    const bool isEac3 = (bsid > 8);

    unsigned int numBlocksCode = 3;
    unsigned substreamId = 0;
    if (isEac3) {
        uint16_t frmsiz = ((mHeader[2] & 0x7) << 8 | mHeader[3]);
        if (littleEndian) {
            // Little endian is far less common. Only calculate for reversed byte order if needed.
            frmsiz = ((mHeader[3] & 0x7) << 8 | mHeader[2]);
        }
        mFrameSizeBytes = (frmsiz + 1) * 2;

        unsigned char bsiByte = littleEndian ? mHeader[3] : mHeader[2];
        const unsigned streamType = bsiByte >> 6;

        // Type 0: These syncframes comprise an independent stream or substream. The program may be
        //         decoded independently of any other substreams that might exist in the bitstream.
        // Type 1: These syncframes comprise a dependent substream. The program must be decoded in
        //         conjunction with the independent substream with which it is associated.
        // Type 2: These syncframes comprise an independent stream or substream that was previously
        //         coded in AC-3. Type 2 streams must be independently decodable, and may not have
        //         any dependent streams associated with them.
        // Type 3: Reserved.
        if (streamType == 0 || streamType == 2) {
            mStreamType = AC3Header::StreamType::STREAMTYPE_MULTIPLE_INDEPENDENT_SUBSTREAMS;
        } else if (streamType == 1) {
            mStreamType =
                AC3Header::StreamType::STREAMTYPE_MULTIPLE_INDEPENDENT_DEPENDENT_SUBSTREAMS;
        } else if (streamType == 3) {
            mStreamType = StreamType::STREAMTYPE_RESERVED;
            return false;
        }
        substreamId = (bsiByte >> 3) & 0x07;

        bsiByte = littleEndian ? mHeader[5] : mHeader[4];
        const uint16_t fscod = bsiByte >> 6;
        if (fscod == 0x3) {
            const uint16_t fscod2 = (bsiByte >> 4) & 0x03;
            mSampleRate = Impl::kEAC3ReducedSampleRateTable[fscod2];
        } else {
            mSampleRate = Impl::kAC3SampleRateTable[fscod];
            numBlocksCode = (bsiByte >> 4) & 0x03;
        }
    } else {
        uint16_t frmsizcod = mHeader[4] & 0x3f;
        uint16_t fscod = mHeader[4] >> 6;
        if (littleEndian) {
            frmsizcod = mHeader[5] & 0x3f;
            fscod = mHeader[5] >> 6;
        }
        mSampleRate = Impl::kAC3SampleRateTable[fscod];
        mFrameSizeBytes = sizeof(uint16_t) * Impl::kAC3FrameSizeTable[frmsizcod][fscod];
    }

    // ATSC A/52:2018 2.3.1.1
    // If an AC-3 bitstream is present in the E-AC-3 bitstream, then the AC-3 bitstream shall be
    // processed as an independent substream assigned with substream ID 0. Dependent substreams
    // shall immediately follow the independent substream with which they are associated. Continue
    // parsing in order to check for dependent substreams in the bitstream. E-AC-3 bitstreams may
    // have more than one substream in the frame. Wait to find the next independent substream 0
    // frame before sending the complete timeslice.
    if (mPrevSyncFrameType != SyncFrameType::SYNCFRAME_UNDEFINED) {
        if (!isEac3) {  // ac3->ac3 or eac3->ac3.
            if (mPrevSyncFrameType == SyncFrameType::SYNCFRAME_AC3 ||
                mPrevSyncFrameType == SyncFrameType::SYNCFRAME_EAC3) {
                mFrameComplete = true;
            }
        } else {  // eac3->eac3.
            // Independently decodable or multiple independent substreams. In case of independently
            // decodable substreams, the substream ID doesn't advance between consecutive sync
            // frames. If the bitstream has multiple independent substreams, then we look for next
            // frame of the independent substream with ID of 0 (i.e. the next I0 frame).
            if (mPrevSyncFrameType == SyncFrameType::SYNCFRAME_EAC3 &&
                mStreamType !=
                AC3Header::StreamType::STREAMTYPE_MULTIPLE_INDEPENDENT_DEPENDENT_SUBSTREAMS &&
                substreamId == 0) {
                mFrameComplete = true;
            }
        }
    }
    mPrevSyncFrameType = isEac3 ? SyncFrameType::SYNCFRAME_EAC3 : SyncFrameType::SYNCFRAME_AC3;
    static const unsigned int SAMPLES_PER_BLOCK = 256;
    switch (numBlocksCode) {
    case 0:
        mSamples = SAMPLES_PER_BLOCK;
        break;
    case 1:
        mSamples = 2 * SAMPLES_PER_BLOCK;
        break;
    case 2:
        mSamples = 3 * SAMPLES_PER_BLOCK;
        break;
    case 3:
        mSamples = 6 * SAMPLES_PER_BLOCK;
        break;
    }

    return mSampleRate > 0;
}

/*static*/ bool ParsingHelpers::parseHeader(const unsigned char* data, unsigned int size,
        AC3Header& out)
{
    bool headerComplete = false;
    unsigned int bytesConsumed = 0;
    while (bytesConsumed < size) {
        if (!out.writeByte(data[bytesConsumed++])) {
            continue;
        }
        if (out.isComplete()) {
            headerComplete = true;
            break;
        }
    }

    return headerComplete;
}

}  // namespace dolby
