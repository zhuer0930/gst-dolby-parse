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

#ifndef _FRAMER_FACTORY_HPP_
#define _FRAMER_FACTORY_HPP_

#include <memory>

#include "Framer.hpp"

namespace dolby
{

class FramerFactory
{
public:
    enum AudioFormat {
        E_AC3,
        AC4,
        ADTS,
        LOAS,
        LATM,
        PCM,
        MAT,
        TRANSFER,
    };

    // If AudioFormat is PCM, frameSize must be greater than 0 (channel count * sample size).
    // This function will return nullptr for unsupported format or frameSize.
    static std::unique_ptr<Framer> create(AudioFormat format, unsigned int frameSize = 0,
                                          unsigned int blockSize = 0, unsigned int duration = 0);

private:
    FramerFactory() {}

    FramerFactory(const FramerFactory&);
    FramerFactory& operator=(const FramerFactory&);
};

}  // namespace dolby

#endif  // _FRAMER_FACTORY_HPP_
