/* GStreamer Dolby Audio Parser Plugin
 * Copyright (C) 2024
 * Based on Dolby libFramer library
 */

#ifndef __GST_DOLBY_PARSE_H__
#define __GST_DOLBY_PARSE_H__

#include <gst/gstelement.h>
#include <gst/base/gstadapter.h>
#include <libFramer/Framer.hpp>
#include <libFramer/FramerFactory.hpp>
#include <memory>
#include <mutex>
#include <queue>

G_BEGIN_DECLS

#define GST_TYPE_DOLBY_PARSE (gst_dolby_parse_get_type())
G_DECLARE_FINAL_TYPE (GstDolbyParse, gst_dolby_parse, GST, DOLBY_PARSE, GstElement)

typedef enum {
    GST_DOLBY_PARSE_FORMAT_AUTO,
    GST_DOLBY_PARSE_FORMAT_AC3,
    GST_DOLBY_PARSE_FORMAT_AC4,
    GST_DOLBY_PARSE_FORMAT_ADTS,
    GST_DOLBY_PARSE_FORMAT_LOAS,
    GST_DOLBY_PARSE_FORMAT_LATM,
    GST_DOLBY_PARSE_FORMAT_MAT
} GstDolbyParseFormat;

#define GST_TYPE_DOLBY_PARSE_FORMAT (gst_dolby_parse_format_get_type())
GType gst_dolby_parse_format_get_type (void);

class GstFramerListener;

struct _GstDolbyParse {
    GstElement element;

    GstPad *sinkpad;
    GstPad *srcpad;

    GstDolbyParseFormat format;
    gboolean format_set_by_user;
    dolby::FramerFactory::AudioFormat framer_format;
    std::unique_ptr<dolby::Framer> framer;
    GstFramerListener *listener;

    GstAdapter *adapter;
    GstCaps *negotiated_caps;
    GstEvent *pending_segment_event;
    guint64 total_in;
    guint64 total_out;
    
    // Thread safety additions - use void pointers for C++ objects
    void *frame_mutex;  // std::mutex*
    void *frame_queue;  // std::queue<GstBuffer*>*
    gboolean processing_frames;
};

struct _GstDolbyParseClass {
    GstElementClass parent_class;
};

GType gst_dolby_parse_get_type (void);

G_END_DECLS

#endif /* __GST_DOLBY_PARSE_H__ */