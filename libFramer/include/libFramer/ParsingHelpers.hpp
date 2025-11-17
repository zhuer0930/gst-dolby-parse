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

#ifndef _PARSING_HELPERS_HPP_
#define _PARSING_HELPERS_HPP_

#include <memory>

namespace dolby
{

class AC3Header
{
public:
    AC3Header();
    ~AC3Header();

    static const unsigned int kHeaderSizeBytes;
    static const unsigned char kSyncWord[];

    // Table E2.1
    enum class StreamType {
        STREAMTYPE_UNDEFINED = -1,
        // An E-AC-3 bit stream must consist of at least one independently decodable stream (type 0
        // or 2)
        STREAMTYPE_MULTIPLE_INDEPENDENT_SUBSTREAMS,
        // E-AC-3 bit streams may be combination of multiple independent (type 0 and 2) and multiple
        // dependent (type 1) substreams
        STREAMTYPE_MULTIPLE_INDEPENDENT_DEPENDENT_SUBSTREAMS,
        STREAMTYPE_RESERVED
    };

    enum class SyncFrameType {
        SYNCFRAME_UNDEFINED = -1,
        SYNCFRAME_AC3,
        SYNCFRAME_EAC3
    };

    unsigned int getFrameSizeBytes() const;
    unsigned int getSampleRate() const;
    unsigned int getDuration() const;
    bool isComplete() const;

    bool writeByte(unsigned char byte);
    void reset();
    const unsigned char* getHeader() const;

    bool hasSubstreams() const;
    bool isFrameComplete() const;

private:
    AC3Header(const AC3Header&);
    AC3Header& operator=(const AC3Header&);

    class Impl;
    std::unique_ptr<Impl> mImpl;
};

class ParsingHelpers
{
public:
    static bool parseHeader(const unsigned char* data, unsigned int size, AC3Header& out);
};

}  // namespace dolby

#endif  // _PARSING_HELPERS_HPP_
