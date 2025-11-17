/* GStreamer Dolby Audio Transform Plugin
 * Copyright (C) 2024
 * Based on Dolby libFramer library
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 */

#ifndef __GST_DOLBY_TRANSFORM_H__
#define __GST_DOLBY_TRANSFORM_H__

#include <gst/gst.h>
#include <gst/base/gstbasetransform.h>
#include <memory>

#include "libFramer/Framer.hpp"
#include "libFramer/FramerFactory.hpp"

/* Forward declaration for C++ class */
class GstTransformFramerListener;

G_BEGIN_DECLS

#define GST_TYPE_DOLBY_TRANSFORM (gst_dolby_transform_get_type())
#define GST_DOLBY_TRANSFORM(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), GST_TYPE_DOLBY_TRANSFORM, GstDolbyTransform))
#define GST_DOLBY_TRANSFORM_CLASS(klass) (G_TYPE_CHECK_CLASS_CAST((klass), GST_TYPE_DOLBY_TRANSFORM, GstDolbyTransformClass))
#define GST_IS_DOLBY_TRANSFORM(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), GST_TYPE_DOLBY_TRANSFORM))
#define GST_IS_DOLBY_TRANSFORM_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE((klass), GST_TYPE_DOLBY_TRANSFORM))

typedef struct _GstDolbyTransform GstDolbyTransform;
typedef struct _GstDolbyTransformClass GstDolbyTransformClass;

/**
 * GstDolbyTransformFormat:
 * @GST_DOLBY_TRANSFORM_FORMAT_AUTO: Auto-detect format
 * @GST_DOLBY_TRANSFORM_FORMAT_AC3: AC3/E-AC3 format
 * @GST_DOLBY_TRANSFORM_FORMAT_AC4: AC4 format
 * @GST_DOLBY_TRANSFORM_FORMAT_ADTS: ADTS format
 * @GST_DOLBY_TRANSFORM_FORMAT_LOAS: LOAS format
 * @GST_DOLBY_TRANSFORM_FORMAT_LATM: LATM format
 * @GST_DOLBY_TRANSFORM_FORMAT_MAT: MAT format
 *
 * Audio format types supported by the transform
 */
typedef enum {
    GST_DOLBY_TRANSFORM_FORMAT_AUTO = 0,
    GST_DOLBY_TRANSFORM_FORMAT_AC3,
    GST_DOLBY_TRANSFORM_FORMAT_AC4,
    GST_DOLBY_TRANSFORM_FORMAT_ADTS,
    GST_DOLBY_TRANSFORM_FORMAT_LOAS,
    GST_DOLBY_TRANSFORM_FORMAT_LATM,
    GST_DOLBY_TRANSFORM_FORMAT_MAT
} GstDolbyTransformFormat;

#define GST_TYPE_DOLBY_TRANSFORM_FORMAT (gst_dolby_transform_format_get_type())
GType gst_dolby_transform_format_get_type (void);

/**
 * GstDolbyTransform:
 *
 * The opaque GstDolbyTransform data structure.
 */
struct _GstDolbyTransform {
    GstBaseTransform element;

    /* Format management */
    GstDolbyTransformFormat format;
    gboolean format_set_by_user;
    dolby::FramerFactory::AudioFormat framer_format;
    std::unique_ptr<dolby::Framer> framer;
    GstTransformFramerListener *listener;

    /* Stream properties */
    guint sample_rate;
    guint channels;
    guint duration_samples;
    gint bitrate;

    /* Buffer management for async processing */
    GMutex output_mutex;
    GQueue *output_frames;

    /* State management */
    gboolean negotiated;
    gboolean sent_codec_tag;
    gboolean passthrough;
    gboolean eos_received;

    /* Timestamp tracking */
    guint64 frame_count;
};

struct _GstDolbyTransformClass {
    GstBaseTransformClass parent_class;
};

GType gst_dolby_transform_get_type(void);

G_END_DECLS

/* Transform framer listener implementation */
class GstTransformFramerListener : public dolby::Framer::Listener
{
public:
    GstTransformFramerListener(GstDolbyTransform *transform) : transform_(transform) {}

    void onFrameAvailable() override;
    void onDrain() override;
    void onSpaceAvailable() override;

private:
    GstDolbyTransform *transform_;
};

#endif /* __GST_DOLBY_TRANSFORM_H__ */
