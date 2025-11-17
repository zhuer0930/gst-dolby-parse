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

#ifndef _AC3_FRAMER_HPP_
#define _AC3_FRAMER_HPP_

#include <libFramer/Framer.hpp>
#include <libFramer/ParsingHelpers.hpp>

namespace dolby
{

class AC3Framer : public Framer
{
public:
    explicit AC3Framer();
    virtual ~AC3Framer() = default;

    unsigned int write(const unsigned char* buffer, unsigned int bytes,
                       long long timestamp) override;
    void drain() override;
    void readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                   unsigned int& duration) override;
    void releaseFrame() override;
    void reset() override;

private:
    AC3Framer(const AC3Framer&);
    AC3Framer& operator=(const AC3Framer&);

    AC3Header mHeader;
    unsigned int mFrameBytesRemaining;
    bool mIsScanning;
};

}  // namespace dolby

#endif  // _AC3_FRAMER_HPP_
