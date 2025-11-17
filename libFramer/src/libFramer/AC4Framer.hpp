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

#ifndef _AC4_FRAMER_HPP_
#define _AC4_FRAMER_HPP_

#include <libFramer/Framer.hpp>

namespace dolby
{

class AC4Framer : public Framer
{
public:
    explicit AC4Framer();
    virtual ~AC4Framer();

    unsigned int write(const unsigned char* buffer, unsigned int bytes,
                       long long timestamp) override;
    void drain() override {}
    void readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                   unsigned int& duration) override;
    void releaseFrame() override;
    void reset() override;

private:
    AC4Framer(const AC4Framer&);
    AC4Framer& operator=(const AC4Framer&);

    void open();
    void close();

    static const int BUFFERSIZE = 16384;
    unsigned int mOffsetInBuffer;
    unsigned int mFrameSizeInBytes;
    unsigned int mDuration;

    void* mTocReader;
    unsigned char* mTocReaderMemory;
    long long mSegmentNumber;
};

}  // namespace dolby

#endif  // _AC4_FRAMER_HPP_
