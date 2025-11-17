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

#ifndef _LATMFRAMER_HXX_
#define _LATMFRAMER_HXX_

#include <libFramer/Framer.hpp>
#include <string>

namespace dolby
{

struct _io;

class LatmFramer : public Framer
{
public:
    explicit LatmFramer();
    virtual ~LatmFramer();

    unsigned int write(const unsigned char* buffer, unsigned int size,
                       long long timestamp) override;
    void drain() override;
    void readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                   unsigned int& duration) override;
    void releaseFrame() override;
    void reset() override;

protected:
    bool mHaveConfig;
    int mObjectType;
    int mSampleRate;
    int mChannelConfig;
    int mNumSubFrames;
    std::string mDsi;
    unsigned int mOffsetInBuffer;
    unsigned char* mPayloadBuffer;
    unsigned int mPayloadLength;

    bool parseStreamMuxConfig(struct _io* src);
};

}  // namespace dolby

#endif
