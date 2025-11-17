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

#ifndef _MAT_FRAMER_HPP_
#define _MAT_FRAMER_HPP_

#include <libFramer/Framer.hpp>

namespace dolby
{

/* Supporting the Dolby MAT transport stream format */
class MATFramer : public Framer
{
public:
    explicit MATFramer();
    virtual ~MATFramer() = default;
    MATFramer(const MATFramer&) = delete;
    MATFramer& operator=(const MATFramer&) = delete;

    void drain() override;
    unsigned int write(const unsigned char* buffer, unsigned int bytes,
                       long long timestamp) override;
    void readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                   unsigned int& duration) override;
    void releaseFrame() override;

private:
    uint32_t mBufferWritePos = 0;
    bool mSyncWordFound = false;

    class Byte
    {
    public:
        Byte(uint8_t value, bool found)
            : mValue(value)
            , mFound(found) {}

        uint8_t getValue() const
        {
            return mValue;
        }

        void setValue(uint8_t value)
        {
            mValue = value;
            mFound = true;
        }

        bool isFound() const
        {
            return mFound;
        }

    private:
        uint8_t mValue = 0;
        bool mFound = false;
    };

    // Parses the length field of a Metadata payload, Top-of-channels audio or Bottom-of-channels
    // audio chunk, and tracks the chunk bytes scanned by a client.
    class Chunk
    {
        // The following sizes are in bytes
        static constexpr auto kLengthSize = 2u;
        static constexpr auto kCrcSize = 2u;

    public:
        Chunk()
            : mLength{{0, false}, {0, false}}
        , mBytesBuffered(0) {}

        void reset()
        {
            mLength[0] = {0, false};
            mLength[1] = {0, false};
            mBytesBuffered = 0;
        }

        bool isLengthScanned() const
        {
            return mLength[0].isFound() && mLength[1].isFound();
        }

        bool isComplete() const
        {
            return getLengthInWords() != 0 && mBytesBuffered == getChunkSize();
        }

        int getNumBytesRemaining() const
        {
            return std::max(0, getChunkSize() - mBytesBuffered);
        }

        void writeLengthByte(unsigned char byte)
        {
            // The first word of the chunk is a length (in words)
            if (!mLength[0].isFound()) {
                mBytesBuffered++;
                mLength[0].setValue(byte);
            } else if (!mLength[1].isFound()) {
                mBytesBuffered++;
                mLength[1].setValue(byte);
            }
        }

        void incrementPayloadBytes(int bytes)
        {
            mBytesBuffered += bytes;
        }

    private:
        Byte mLength[2];
        int mBytesBuffered;

        int getChunkSize() const
        {
            return kLengthSize + 2 * getLengthInWords() + kCrcSize;
        }

        int getLengthInWords() const
        {
            return isLengthScanned() ? (mLength[0].getValue() << 8) + mLength[1].getValue() : 0;
        }
    };

    Chunk mMetadata;
    Chunk mTopOfChannels;
    Chunk mBottomOfChannels;

    void findSyncWord(const unsigned char* buffer, const unsigned int bytes, uint32_t& cursor);

    /**
     * Scan the buffer for the chunk, starting at cursor, and copy all found bytes into the framer
     * buffer. If the chunk has already been scanned and buffered, no further scanning is performed.
     * This function supports scanning of MAT transport frame chunk types "metadata",
     * "top-of-channels" and "bottom-of-channels".
     *
     * @param buffer Pointer to buffer.
     * @param bytes Number of bytes in the buffer.
     * @param chunk MAT chunk to scan for.
     * @param cursor The buffer position to start the scan from.
     */
    void scanChunk(const unsigned char* buffer, const unsigned int bytes, Chunk& chunk,
                   uint32_t& cursor);
};

}  // namespace dolby

#endif  // _MAT_FRAMER_HPP_