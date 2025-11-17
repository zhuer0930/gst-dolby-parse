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

#include <cassert>
#include <libFramer/FramerFactory.hpp>

#include "AC3Framer.hpp"
#ifndef DOLBY_EXCLUDE_AC4
#include "AC4Framer.hpp"
#endif
#include "AdtsFramer.hpp"
#include "LatmFramer.hpp"
#include "LoasFramer.hpp"
#ifndef DOLBY_EXCLUDE_MAT
#include "MATFramer.hpp"
#endif
#include "PcmFramer.hpp"
#include "TransferFramer.hpp"

namespace dolby
{

std::unique_ptr<Framer> FramerFactory::create(AudioFormat format, unsigned int frameSize,
        unsigned int blockSize, unsigned int duration)
{
    switch (format) {
    case E_AC3:
        return std::make_unique<AC3Framer>();
#ifndef DOLBY_EXCLUDE_AC4
    case AC4:
        return std::make_unique<AC4Framer>();
#endif
    case ADTS:
        return std::make_unique<AdtsFramer>();
    case LOAS:
        return std::make_unique<LoasFramer>();
    case LATM:
        return std::make_unique<LatmFramer>();
#ifndef DOLBY_EXCLUDE_MAT
    case MAT:
        return std::make_unique<MATFramer>();
#endif
    case PCM:
        assert(frameSize > 0);
        assert(blockSize > 0);
        if (frameSize > 0 && blockSize > 0) {
            return std::make_unique<PcmFramer>(frameSize, blockSize);
        }
        break;
    case TRANSFER:
        return std::make_unique<TransferFramer>(duration);
    default:
        break;
    }
    return nullptr;
}

}  // namespace dolby
