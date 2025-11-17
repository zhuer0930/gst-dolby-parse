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

#ifndef _ADTSFRAMER_HXX_
#define _ADTSFRAMER_HXX_

#include <libFramer/Framer.hpp>

namespace dolby
{

class AdtsFramer : public Framer
{
public:
    explicit AdtsFramer();
    virtual ~AdtsFramer();

    unsigned int write(const unsigned char* buffer, unsigned int bytes,
                       long long timestamp) override;
    void drain() override;
    void readFrame(const unsigned char*& buffer, unsigned& bytes, long long& timestamp,
                   unsigned int& duration) override;
    void releaseFrame() override;
    void reset() override;

private:
    // Points to start of ADTS frame
    unsigned char* mAdtsFrame;
    // ADTS frame size value parsed from variable header for the frame
    unsigned int mAdtsFrameLength;
    // Byte offset within mBuffer where next frame shall be written to
    unsigned int mBufferWritePos;
};

}  // namespace dolby

#endif  //_ADTSFRAMER_HXX_
