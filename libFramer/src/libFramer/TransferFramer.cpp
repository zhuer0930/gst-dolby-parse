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

#include "TransferFramer.hpp"

#include <cstring>

namespace dolby
{

TransferFramer::TransferFramer(unsigned int duration)
    : Framer()
{
    mDuration = duration;
}

void TransferFramer::drain() {}

void TransferFramer::readFrame(const unsigned char*& buffer, unsigned& bytes, long long& ts,
                               unsigned int& duration)
{
    buffer = mBuffer.data();
    bytes = static_cast<unsigned>(mBuffer.size());
    ts = mTimestamp;
    duration = mDuration;
}

void TransferFramer::releaseFrame()
{
    mBuffer.clear();
    notifySpaceAvailable();
}

void TransferFramer::reset()
{
    Framer::reset();
    mBuffer.clear();
}

unsigned int TransferFramer::write(const unsigned char* buffer, unsigned int bytes,
                                   long long timestamp)
{
    mBuffer.resize(bytes);
    memcpy(&mBuffer[0], buffer, bytes);
    mTimestamp = timestamp;
    notifyFrameAvailable();
    return bytes;
}
}  // namespace dolby
