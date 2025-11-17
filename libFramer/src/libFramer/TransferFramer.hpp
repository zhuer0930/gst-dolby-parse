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

#ifndef _TRANSFER_FRAMER_HPP_
#define _TRANSFER_FRAMER_HPP_

#include <libFramer/Framer.hpp>

namespace dolby
{

/**
 * This framer makes available bytes written into it without any parsing.
 */
class TransferFramer : public Framer
{
public:
    explicit TransferFramer(unsigned int duration);
    virtual ~TransferFramer() = default;

    unsigned int write(const unsigned char* buffer, unsigned int bytes,
                       long long timestamp) override;
    void drain() override;
    void readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                   unsigned int& duration) override;
    void releaseFrame() override;
    void reset() override;

private:
    TransferFramer(const TransferFramer&);
    TransferFramer& operator=(const TransferFramer&);
};

}  // namespace dolby

#endif  // _TRANSFER_FRAMER_HPP_
