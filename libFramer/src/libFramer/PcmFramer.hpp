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

#ifndef _PCM_FRAMER_HPP_
#define _PCM_FRAMER_HPP_

#include <libFramer/Framer.hpp>

namespace dolby
{

class PcmFramer : public Framer
{
public:
    explicit PcmFramer(unsigned int frameSize, unsigned int blockSize);
    virtual ~PcmFramer() = default;

    void drain() override;
    void setBlockSize(unsigned int blockSize) override;
    unsigned int write(const unsigned char* buffer, unsigned int bytes,
                       long long timestamp) override;
    void readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                   unsigned int& duration) override;
    void releaseFrame() override;

private:
    PcmFramer(const PcmFramer&);
    PcmFramer& operator=(const PcmFramer&);

    const unsigned int mFrameSize;
    unsigned int mBlockSize;
};

}  // namespace dolby

#endif  // _PCM_FRAMER_HPP_
