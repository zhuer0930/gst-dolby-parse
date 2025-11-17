/******************************************************************************
 * This program is protected under international and U.S. copyright laws as
 * an unpublished work. This program is confidential and proprietary to the
 * copyright owners. Reproduction or disclosure, in whole or in part, or the
 * production of derivative works therefrom without the express permission of
 * the copyright owners is prohibited.
 *
 *                  Copyright (C) 2018-2023 by Dolby International AB.
 *                            All rights reserved.
 ******************************************************************************/

#ifndef _FRAMER_HPP_
#define _FRAMER_HPP_

#include <algorithm>
#include <list>
#include <sstream>
#include <string>
#include <vector>

namespace dolby
{

/**
 * Helper class for the client/supplier to prepare a frame of audio samples before pushing it into
 * a libMSD input queue buffer.
 *
 * In this class, "frame" refers to a frame of non-PCM data or a "block" of PCM data.
 *
 * Audio samples written to the framer will be parsed based upon the requested parser type
 * (eg: AC3, E-AC3, PCM, etc) and allows the client to read an available frame.
 *
 * Framer provides a Listener interface to observe framer events.
 *
 * @note This interface is not threadsafe.
 */
class Framer
{
public:
    class Listener
    {
    public:
        virtual ~Listener() = default;
        /* Framer contains one frame of non-PCM data or one block of PCM data */
        virtual void onFrameAvailable() = 0;

        /* Framer contains the remaining bytes of non-PCM data or PCM data */
        virtual void onDrain() = 0;

        /* Framer contains less than one frame of non-PCM data or one block of PCM data */
        virtual void onSpaceAvailable() = 0;
    };

    explicit Framer()
        : mBytesInBuffer(0)
        , mTimestamp(0ll)
        , mDuration(0)
        , mFrameComplete(false)

    {}

    virtual ~Framer() = default;

    /**
     * @return A string containing version information of framer.
     */
    std::string version()
    {
        std::ostringstream oss;
        static constexpr uint16_t kMajorVersion = 1;
        static constexpr uint16_t kMinorVersion = 0;
        static constexpr uint16_t kPatchVersion = 0;
        oss << kMajorVersion << ".";
        oss << kMinorVersion << ".";
        oss << kPatchVersion;

        return oss.str();
    }

    /**
     * Write audio data to be framed.
     * Returns when either all bytes are consumed or one complete frame is prepared.
     *
     * @param buffer A valid input buffer.
     * @param bytes The number of bytes requested to write.
     * @param timestamp The input buffer timestamp in samples, default is set to 0.
     * @return The number of bytes written.
     *
     * @note This is a non blocking implementation.
     *
     * [FIXME] : Clients should be allowed to send timestamp in nanoseconds and framer needs to
     * convert this to samples using sample rate available in the framer.
     */
    virtual unsigned int write(const unsigned char* buffer, unsigned int bytes,
                               long long timestamp = 0) = 0;

    /**
     * Make available the partial audio data remaining in the framer buffer.
     *
     * * [FIXME] : Drain violates the API contract that notifyFrameAvailable will be called when
     * drain is called irrespective of whether the framer has buffered a full frame or not. This is
     * very counterintuitive. Remove this API since framer drain is not needed.
     *
     */
    virtual void drain() = 0;

    /**
     * Read the framer buffer and corresponding information.
     *
     * If a frame is not yet available when calling this API, it returns a nullptr buffer and the
     * size of the frame in bytes will be reported as zero.
     *
     * @param buffer A buffer containing a frame.
     * @param bytes Size of the frame in bytes.
     * @param timestamp Timestamp of the frame in samples.
     * @param duration Duration of the frame in samples.
     *
     * @note This is a non blocking implementation.
     */
    virtual void readFrame(const unsigned char*& buffer, unsigned& bytes, long long& timestamp,
                           unsigned int& duration) = 0;

    /**
     * Call this method once an available frame from framer is processed by the client so that
     * the framer can continue to prepare another frame.
     *
     */
    virtual void releaseFrame() = 0;

    /**
     * Reset the framer state, including flushing the framer internal buffer.
     */
    virtual void reset()
    {
        mBytesInBuffer = 0u;
        mTimestamp = 0ll;
        mDuration = 0u;
        mFrameComplete = false;
    }

    /**
     * Reset the framer state, including flushing the framer internal buffer.
     */
    virtual void setBlockSize(unsigned int blockSize)
    {
        (void)blockSize;
    };
    /**
     * Register object to listen for framer buffer state.
     *
     * @param listener Object to register.
     *
     */
    virtual void addListener(Listener& listener)
    {
        if (std::find(mListeners.begin(), mListeners.end(), &listener) == mListeners.end()) {
            mListeners.push_back(&listener);
        }
    }

    /**
     * Remove object from listening to framer buffer state.
     *
     * @param listener Object to remove.
     *
     */
    virtual void removeListener(Listener& listener)
    {
        mListeners.remove(&listener);
    }

protected:
    std::list<Listener*> mListeners;
    std::vector<unsigned char> mBuffer;
    unsigned int mBytesInBuffer;
    long long mTimestamp;
    unsigned int mDuration;
    bool mFrameComplete;

    void notifyFrameAvailable()
    {
        for (const auto& listener : mListeners) {
            listener->onFrameAvailable();
        }
    }

    void notifyDrain()
    {
        for (const auto& listener : mListeners) {
            listener->onDrain();
        }
    }

    void notifySpaceAvailable()
    {
        for (const auto& listener : mListeners) {
            listener->onSpaceAvailable();
        }
    }

private:
    Framer(const Framer&);
    Framer& operator=(const Framer&);
};

}  // namespace dolby

#endif  // _FRAMER_HPP_
