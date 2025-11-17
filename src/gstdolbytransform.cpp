/* GStreamer Dolby Audio Transform Plugin
 * Copyright (C) 2024
 * Based on Dolby libFramer library
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <string.h>
#include <gst/gst.h>
#include <gst/base/gstbasetransform.h>
#include <gst/pbutils/pbutils.h>

#include "gstdolbytransform.h"
#include "libFramer/ParsingHelpers.hpp"

GST_DEBUG_CATEGORY_STATIC (dolby_transform_debug);
#define GST_CAT_DEFAULT dolby_transform_debug

/* Properties */
enum {
    PROP_0,
    PROP_FORMAT
};

/* Pad templates */
static GstStaticPadTemplate sink_template = GST_STATIC_PAD_TEMPLATE ("sink",
        GST_PAD_SINK,
        GST_PAD_ALWAYS,
        GST_STATIC_CAPS ("application/octet-stream; "
                         "audio/x-dolby-raw"));

static GstStaticPadTemplate src_template = GST_STATIC_PAD_TEMPLATE ("src",
        GST_PAD_SRC,
        GST_PAD_ALWAYS,
        GST_STATIC_CAPS ("audio/x-ac3; "
                         "audio/x-eac3; "
                         "audio/x-ac4; "
                         "audio/mpeg, mpegversion=(int){2,4}; "
                         "audio/x-mat"));

/* Function declarations */
static void gst_dolby_transform_class_init (GstDolbyTransformClass * klass);
static void gst_dolby_transform_init (GstDolbyTransform * transform);
static void gst_dolby_transform_finalize (GObject * object);

static void gst_dolby_transform_set_property (GObject * object, guint prop_id,
        const GValue * value, GParamSpec * pspec);
static void gst_dolby_transform_get_property (GObject * object, guint prop_id,
        GValue * value, GParamSpec * pspec);

static gboolean gst_dolby_transform_start (GstBaseTransform * trans);
static gboolean gst_dolby_transform_stop (GstBaseTransform * trans);
static GstFlowReturn gst_dolby_transform_submit_input_buffer (GstBaseTransform * trans,
        gboolean is_discont, GstBuffer * input);
static GstFlowReturn gst_dolby_transform_generate_output (GstBaseTransform * trans,
        GstBuffer ** outbuf);
static gboolean gst_dolby_transform_transform_size (GstBaseTransform * trans,
        GstPadDirection direction, GstCaps * caps, gsize size,
        GstCaps * othercaps, gsize * othersize);
static GstCaps *gst_dolby_transform_transform_caps (GstBaseTransform * trans,
        GstPadDirection direction, GstCaps * caps, GstCaps * filter);
static gboolean gst_dolby_transform_set_caps (GstBaseTransform * trans,
        GstCaps * incaps, GstCaps * outcaps);
static gboolean gst_dolby_transform_sink_event (GstBaseTransform * trans, GstEvent * event);

/* GType registration */
#define gst_dolby_transform_parent_class parent_class
G_DEFINE_TYPE (GstDolbyTransform, gst_dolby_transform, GST_TYPE_BASE_TRANSFORM);

/* Format enum registration */
GType
gst_dolby_transform_format_get_type (void)
{
    static GType format_type = 0;
    static const GEnumValue format_values[] = {
        {GST_DOLBY_TRANSFORM_FORMAT_AUTO, "Auto-detect format", "auto"},
        {GST_DOLBY_TRANSFORM_FORMAT_AC3, "AC3/E-AC3 format", "ac3"},
        {GST_DOLBY_TRANSFORM_FORMAT_AC4, "AC4 format", "ac4"},
        {GST_DOLBY_TRANSFORM_FORMAT_ADTS, "ADTS format", "adts"},
        {GST_DOLBY_TRANSFORM_FORMAT_LOAS, "LOAS format", "loas"},
        {GST_DOLBY_TRANSFORM_FORMAT_LATM, "LATM format", "latm"},
        {GST_DOLBY_TRANSFORM_FORMAT_MAT, "MAT format", "mat"},
        {0, NULL, NULL}
    };

    if (!format_type) {
        format_type = g_enum_register_static ("GstDolbyTransformFormat", format_values);
    }
    return format_type;
}

/* Helper functions */
static dolby::FramerFactory::AudioFormat
gst_dolby_transform_format_to_framer_format (GstDolbyTransformFormat format)
{
    switch (format) {
    case GST_DOLBY_TRANSFORM_FORMAT_AC3:
        return dolby::FramerFactory::E_AC3;
    case GST_DOLBY_TRANSFORM_FORMAT_AC4:
        return dolby::FramerFactory::AC4;
    case GST_DOLBY_TRANSFORM_FORMAT_ADTS:
        return dolby::FramerFactory::ADTS;
    case GST_DOLBY_TRANSFORM_FORMAT_LOAS:
        return dolby::FramerFactory::LOAS;
    case GST_DOLBY_TRANSFORM_FORMAT_LATM:
        return dolby::FramerFactory::LATM;
    case GST_DOLBY_TRANSFORM_FORMAT_MAT:
        return dolby::FramerFactory::MAT;
    default:
        return dolby::FramerFactory::E_AC3; // fallback
    }
}

static const gchar *
gst_dolby_transform_format_to_mime (GstDolbyTransformFormat format)
{
    switch (format) {
    case GST_DOLBY_TRANSFORM_FORMAT_AC3:
        return "audio/x-ac3";
    case GST_DOLBY_TRANSFORM_FORMAT_AC4:
        return "audio/x-ac4";
    case GST_DOLBY_TRANSFORM_FORMAT_ADTS:
        return "audio/mpeg";
    case GST_DOLBY_TRANSFORM_FORMAT_LOAS:
    case GST_DOLBY_TRANSFORM_FORMAT_LATM:
        return "audio/mpeg";
    case GST_DOLBY_TRANSFORM_FORMAT_MAT:
        return "audio/x-mat";
    default:
        return "application/octet-stream";
    }
}

/* Class initialization */
static void
gst_dolby_transform_class_init (GstDolbyTransformClass * klass)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
    GstElementClass *element_class = GST_ELEMENT_CLASS (klass);
    GstBaseTransformClass *transform_class = GST_BASE_TRANSFORM_CLASS (klass);

    GST_DEBUG_CATEGORY_INIT (dolby_transform_debug, "dolbytransform", 0,
                             "Dolby audio transform");

    gobject_class->set_property = gst_dolby_transform_set_property;
    gobject_class->get_property = gst_dolby_transform_get_property;
    gobject_class->finalize = gst_dolby_transform_finalize;

    g_object_class_install_property (gobject_class, PROP_FORMAT,
                                     g_param_spec_enum ("format", "Format",
                                             "Audio format to parse",
                                             GST_TYPE_DOLBY_TRANSFORM_FORMAT, GST_DOLBY_TRANSFORM_FORMAT_AUTO,
                                             (GParamFlags) (G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));

    gst_element_class_add_static_pad_template (element_class, &sink_template);
    gst_element_class_add_static_pad_template (element_class, &src_template);

    gst_element_class_set_static_metadata (element_class,
                                           "Dolby Audio Transform", "Codec/Parser/Audio",
                                           "Transform for Dolby audio streams using libFramer",
                                           "Your Name <your.email@example.com>");

    transform_class->start = GST_DEBUG_FUNCPTR (gst_dolby_transform_start);
    transform_class->stop = GST_DEBUG_FUNCPTR (gst_dolby_transform_stop);
    transform_class->transform_size = GST_DEBUG_FUNCPTR (gst_dolby_transform_transform_size);
    /* No transform function - using submit_input_buffer + generate_output pattern */
    transform_class->generate_output = GST_DEBUG_FUNCPTR (gst_dolby_transform_generate_output);
    transform_class->submit_input_buffer = GST_DEBUG_FUNCPTR (gst_dolby_transform_submit_input_buffer);
    transform_class->transform_caps = GST_DEBUG_FUNCPTR (gst_dolby_transform_transform_caps);
    transform_class->set_caps = GST_DEBUG_FUNCPTR (gst_dolby_transform_set_caps);
    transform_class->sink_event = GST_DEBUG_FUNCPTR (gst_dolby_transform_sink_event);

    /* Configure transform behavior */
    transform_class->passthrough_on_same_caps = FALSE;
    transform_class->transform_ip_on_passthrough = FALSE;
}

static void
gst_dolby_transform_init (GstDolbyTransform * transform)
{
    /* Initialize properties */
    transform->format = GST_DOLBY_TRANSFORM_FORMAT_AUTO;
    transform->format_set_by_user = FALSE;
    transform->sample_rate = 0;
    transform->channels = 0;
    transform->duration_samples = 0;
    transform->bitrate = -1;

    /* Initialize state */
    transform->negotiated = FALSE;
    transform->sent_codec_tag = FALSE;
    transform->passthrough = FALSE;
    transform->eos_received = FALSE;
    transform->frame_count = 0;

    /* Initialize buffer management */
    g_mutex_init (&transform->output_mutex);
    transform->output_frames = g_queue_new ();

    /* Initialize libFramer components */
    transform->framer = nullptr;
    transform->listener = nullptr;

    GST_DEBUG_OBJECT (transform, "Initialized dolby transform");
}

static void
gst_dolby_transform_finalize (GObject * object)
{
    GstDolbyTransform *transform = GST_DOLBY_TRANSFORM (object);

    GST_DEBUG_OBJECT (transform, "Finalizing");

    /* Clean up libFramer */
    if (transform->listener) {
        delete transform->listener;
        transform->listener = nullptr;
    }

    if (transform->framer) {
        transform->framer.reset();
    }

    /* Clean up output queue */
    if (transform->output_frames) {
        GstBuffer *buffer;
        while ((buffer = (GstBuffer*)g_queue_pop_head(transform->output_frames))) {
            gst_buffer_unref(buffer);
        }
        g_queue_free(transform->output_frames);
        transform->output_frames = NULL;
    }

    g_mutex_clear (&transform->output_mutex);

    G_OBJECT_CLASS (parent_class)->finalize (object);
}

/* Property functions */
static void
gst_dolby_transform_set_property (GObject * object, guint prop_id,
                                  const GValue * value, GParamSpec * pspec)
{
    GstDolbyTransform *transform = GST_DOLBY_TRANSFORM (object);

    switch (prop_id) {
    case PROP_FORMAT:
        transform->format = (GstDolbyTransformFormat) g_value_get_enum (value);
        transform->format_set_by_user = TRUE;
        GST_INFO_OBJECT (transform, "Format set to: %d", transform->format);
        /* Reset framer when format changes */
        if (transform->framer) {
            transform->framer.reset();
            if (transform->listener) {
                delete transform->listener;
                transform->listener = nullptr;
            }
        }
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
        break;
    }
}

static void
gst_dolby_transform_get_property (GObject * object, guint prop_id,
                                  GValue * value, GParamSpec * pspec)
{
    GstDolbyTransform *transform = GST_DOLBY_TRANSFORM (object);

    switch (prop_id) {
    case PROP_FORMAT:
        g_value_set_enum (value, transform->format);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
        break;
    }
}

/* Transform lifecycle functions */
static gboolean
gst_dolby_transform_start (GstBaseTransform * trans)
{
    GstDolbyTransform *transform = GST_DOLBY_TRANSFORM (trans);

    GST_DEBUG_OBJECT (transform, "Starting transform");

    /* Explicitly disable passthrough mode */
    gst_base_transform_set_passthrough (trans, FALSE);

    /* Reset state */
    transform->negotiated = FALSE;
    transform->sent_codec_tag = FALSE;
    transform->passthrough = FALSE;
    transform->duration_samples = 0;

    /* Create framer if format is set */
    if (transform->format != GST_DOLBY_TRANSFORM_FORMAT_AUTO && !transform->framer) {
        transform->framer_format = gst_dolby_transform_format_to_framer_format (transform->format);
        transform->framer = dolby::FramerFactory::create (transform->framer_format);

        if (!transform->framer) {
            GST_ERROR_OBJECT (transform, "Failed to create framer for format %d", transform->format);
            return FALSE;
        }

        /* Create listener */
        if (!transform->listener) {
            transform->listener = new GstTransformFramerListener(transform);
        }
        transform->framer->addListener (*transform->listener);
        GST_INFO_OBJECT (transform, "Created framer for format: %d", transform->format);
    }

    return TRUE;
}

static gboolean
gst_dolby_transform_stop (GstBaseTransform * trans)
{
    GstDolbyTransform *transform = GST_DOLBY_TRANSFORM (trans);

    GST_DEBUG_OBJECT (transform, "Stopping transform");

    /* Clean up framer */
    if (transform->listener) {
        delete transform->listener;
        transform->listener = nullptr;
    }

    if (transform->framer) {
        transform->framer.reset();
    }

    /* Clear output queue */
    g_mutex_lock (&transform->output_mutex);
    GstBuffer *buffer;
    while ((buffer = (GstBuffer*)g_queue_pop_head(transform->output_frames))) {
        gst_buffer_unref(buffer);
    }
    g_mutex_unlock (&transform->output_mutex);

    return TRUE;
}

/* Caps negotiation */
static GstCaps *
gst_dolby_transform_transform_caps (GstBaseTransform * trans,
                                    GstPadDirection direction, GstCaps * caps, GstCaps * filter)
{
    GstCaps *result;
    GstPad *pad;

    if (direction == GST_PAD_SINK) {
        pad = GST_BASE_TRANSFORM_SRC_PAD (trans);
    } else {
        pad = GST_BASE_TRANSFORM_SINK_PAD (trans);
    }

    result = gst_pad_get_pad_template_caps (pad);

    if (filter) {
        GstCaps *intersection = gst_caps_intersect_full (filter, result, GST_CAPS_INTERSECT_FIRST);
        gst_caps_unref (result);
        result = intersection;
    }

    return result;
}

static gboolean
gst_dolby_transform_set_caps (GstBaseTransform * trans, GstCaps * incaps, GstCaps * outcaps)
{
    GstDolbyTransform *transform = GST_DOLBY_TRANSFORM (trans);

    GST_DEBUG_OBJECT (transform, "Set caps - in: %" GST_PTR_FORMAT " out: %" GST_PTR_FORMAT, incaps, outcaps);

    transform->negotiated = TRUE;
    return TRUE;
}

static gboolean
gst_dolby_transform_sink_event (GstBaseTransform * trans, GstEvent * event)
{
    GstDolbyTransform *transform = GST_DOLBY_TRANSFORM (trans);

    switch (GST_EVENT_TYPE (event)) {
    case GST_EVENT_EOS:
        GST_DEBUG_OBJECT (transform, "Received EOS event");
        transform->eos_received = TRUE;
        if (transform->framer) {
            /* This will synchronously queue the final frame if any data is left */
            transform->framer->drain();
        }
        /* Now, chain up to the parent class. The parent class's EOS handler
         * will drain the transform by calling generate_output() until it
         * returns something other than GST_FLOW_OK. This will push our
         * just-queued final frame, and then the final EOS. */
        return GST_BASE_TRANSFORM_CLASS (parent_class)->sink_event (trans, event);
    case GST_EVENT_STREAM_START: {
        gboolean ret = GST_BASE_TRANSFORM_CLASS (parent_class)->sink_event (trans, event);
        if (!ret)
            return ret;

        GstCaps *caps = gst_caps_new_simple (gst_dolby_transform_format_to_mime(transform->format),
                                             "framed", G_TYPE_BOOLEAN, TRUE,
                                             "rate", G_TYPE_INT, transform->sample_rate,
                                             "channels", G_TYPE_INT, transform->channels,
                                             NULL);
        if (transform->format == GST_DOLBY_TRANSFORM_FORMAT_ADTS) {
            gst_caps_set_simple(caps, "stream-format", G_TYPE_STRING, "adts", NULL);
            gst_caps_set_simple(caps, "mpegversion", G_TYPE_INT, 4, NULL);
        } else if (transform->format == GST_DOLBY_TRANSFORM_FORMAT_LOAS) {
            gst_caps_set_simple(caps, "stream-format", G_TYPE_STRING, "loas", NULL);
            gst_caps_set_simple(caps, "mpegversion", G_TYPE_INT, 4, NULL);
        } else if (transform->format == GST_DOLBY_TRANSFORM_FORMAT_LATM) {
            gst_caps_set_simple(caps, "stream-format", G_TYPE_STRING, "latm", NULL);
            gst_caps_set_simple(caps, "mpegversion", G_TYPE_INT, 4, NULL);
        }

        gst_pad_set_caps(GST_BASE_TRANSFORM_SRC_PAD(trans), caps);
        gst_caps_unref(caps);

        return TRUE;
    }
    default:
        return GST_BASE_TRANSFORM_CLASS (parent_class)->sink_event (trans, event);
    }
}

static gboolean
gst_dolby_transform_transform_size (GstBaseTransform * trans,
                                    GstPadDirection direction, GstCaps * caps, gsize size,
                                    GstCaps * othercaps, gsize * othersize)
{
    /* We can't predict the output size, so we return FALSE and let GstBaseTransform handle it */
    return FALSE;
}

/* Submit input buffer for partial consumption handling */
static GstFlowReturn
gst_dolby_transform_submit_input_buffer (GstBaseTransform * trans,
        gboolean is_discont, GstBuffer * input)
{
    GstDolbyTransform *transform = GST_DOLBY_TRANSFORM (trans);
    GstMapInfo in_map;
    GstFlowReturn ret = GST_FLOW_OK;

    // Ensure input buffer is writable (parent class might pass a read-only buffer)
    input = gst_buffer_make_writable (input);

    if (!gst_buffer_map (input, &in_map, GST_MAP_READ)) {
        GST_ERROR_OBJECT (transform, "Failed to map input buffer");
        gst_buffer_unref (input);
        return GST_FLOW_ERROR;
    }

    GST_DEBUG_OBJECT (transform, "Submit input buffer: %zu bytes", in_map.size);

    // Feed data to the framer
    if (transform->framer) {
        gsize remaining_size = in_map.size;
        guint8 *data_ptr = in_map.data;

        while (remaining_size > 0) {
            guint bytes_written = transform->framer->write(data_ptr, remaining_size, 0);
            GST_DEBUG_OBJECT(transform, "Framer consumed %u/%zu bytes", bytes_written, remaining_size);

            if (bytes_written == 0) {
                GST_WARNING_OBJECT(transform, "Framer stopped consuming data. Assuming stream error.");
                //ret = GST_FLOW_ERROR;
                break;
            }

            data_ptr += bytes_written;
            remaining_size -= bytes_written;
        }
    } else {
        // No framer (uninitialized): drop buffer and try again later
        GST_WARNING_OBJECT (transform, "No framer available, dropping buffer");
    }

    // Release the mapping and the buffer
    gst_buffer_unmap (input, &in_map);
    gst_buffer_unref (input);

    GST_DEBUG_OBJECT(transform, "Submit input buffer returning %s", gst_flow_get_name(ret));
    return ret;
}

/* No transform function needed - we use submit_input_buffer + generate_output pattern */

/* Generate output function for multi-frame support */
static GstFlowReturn
gst_dolby_transform_generate_output (GstBaseTransform * trans, GstBuffer ** outbuf)
{
    GstDolbyTransform *transform = GST_DOLBY_TRANSFORM (trans);
    GstFlowReturn ret = GST_FLOW_OK;

    g_mutex_lock (&transform->output_mutex);

    if (!g_queue_is_empty(transform->output_frames)) {
        GstBuffer *frame_buf = (GstBuffer*)g_queue_pop_head(transform->output_frames);

        GST_DEBUG_OBJECT (transform, "Generate output: got frame, remaining in queue: %u",
                          g_queue_get_length(transform->output_frames));

        *outbuf = frame_buf;
        ret = GST_FLOW_OK;
    } else {
        if (transform->eos_received) {
            GST_DEBUG_OBJECT (transform, "All frames sent, pushing EOS");
            *outbuf = NULL;
            ret = GST_FLOW_EOS;
        } else {
            *outbuf = NULL;
            ret = GST_FLOW_OK; /* No more frames available for now */
            GST_DEBUG_OBJECT (transform, "Generate output: no more frames");
        }
    }

    g_mutex_unlock (&transform->output_mutex);
    return ret;
}

/* Framer listener implementation */
void GstTransformFramerListener::onFrameAvailable()
{
    GST_DEBUG_OBJECT (transform_, "Frame available callback");

    if (!transform_->framer) {
        GST_WARNING_OBJECT (transform_, "No framer in callback");
        return;
    }

    /* Extract frame from framer */
    const unsigned char *frame_data;
    unsigned frame_bytes;
    long long timestamp;
    unsigned int duration;

    transform_->framer->readFrame(frame_data, frame_bytes, timestamp, duration);

    if (frame_data && frame_bytes > 0) {
        /* Create GstBuffer from frame data */
        GstBuffer *frame_buf = gst_buffer_new_allocate (NULL, frame_bytes, NULL);
        if (frame_buf) {
            GstMapInfo map;
            if (gst_buffer_map (frame_buf, &map, GST_MAP_WRITE)) {
                memcpy (map.data, frame_data, frame_bytes);
                gst_buffer_unmap (frame_buf, &map);

                /* Extract stream properties from complete frame data if not already done */
                if (transform_->sample_rate == 0 && frame_bytes > 0) {
                    switch (transform_->format) {
                    case GST_DOLBY_TRANSFORM_FORMAT_AC3: {
                        dolby::AC3Header ac3_header;
                        if (dolby::ParsingHelpers::parseHeader(frame_data, frame_bytes, ac3_header)) {
                            transform_->sample_rate = ac3_header.getSampleRate();
                            transform_->duration_samples = ac3_header.getDuration();
                            GST_INFO_OBJECT (transform_, "Extracted AC3 info from frame: rate=%u, duration=%u",
                                             transform_->sample_rate, transform_->duration_samples);
                        }
                        break;
                    }
                    case GST_DOLBY_TRANSFORM_FORMAT_ADTS:
                        transform_->duration_samples = 1024;
                        if (transform_->sample_rate == 0) {
                            transform_->sample_rate = 48000; /* FIXME: Using fake sample rate */
                        }
                        if (transform_->channels == 0) {
                            transform_->channels = 2; /* FIXME: Using fake channel count */
                        }
                        GST_DEBUG_OBJECT (transform_, "ADTS format: fixed duration=1024");
                        break;
                    default:
                        GST_DEBUG_OBJECT (transform_, "Format %d: no sample rate extraction implemented", transform_->format);
                        break;
                    }
                }

                /* Set frame metadata */
                if (transform_->sample_rate > 0 && transform_->duration_samples > 0) {
                    /* Calculate timestamps based on frame count, as the timestamp from the
                     * framer is not reliable in the current implementation. */
                    GstClockTime pts = gst_util_uint64_scale_int (transform_->frame_count * transform_->duration_samples,
                                       GST_SECOND, transform_->sample_rate);
                    GstClockTime gst_duration = gst_util_uint64_scale_int (duration,
                                                GST_SECOND, transform_->sample_rate);

                    GST_BUFFER_PTS (frame_buf) = pts;
                    GST_BUFFER_DTS (frame_buf) = pts;
                    GST_BUFFER_DURATION (frame_buf) = gst_duration;

                    transform_->frame_count++;

                    GST_DEBUG_OBJECT (transform_, "Frame metadata: PTS=%s, duration=%s",
                                      GST_TIME_ARGS (pts), GST_TIME_ARGS (gst_duration));
                } else {
                    GST_DEBUG_OBJECT (transform_, "No sample rate/duration info for timestamp calculation");
                }

                /* Add to output queue */
                g_mutex_lock (&transform_->output_mutex);
                g_queue_push_tail (transform_->output_frames, frame_buf);
                g_mutex_unlock (&transform_->output_mutex);

                GST_DEBUG_OBJECT (transform_, "Added frame to queue, size: %u", frame_bytes);
            } else {
                gst_buffer_unref (frame_buf);
                GST_ERROR_OBJECT (transform_, "Failed to map frame buffer");
            }
        }
        transform_->framer->releaseFrame();
    }
}

void GstTransformFramerListener::onDrain()
{
    GST_DEBUG_OBJECT (transform_, "Drain callback, treating as frame available");
    // The drain callback indicates the framer is making its remaining buffered
    // data available as a final frame. We can call onFrameAvailable() to
    // trigger the same logic used for regular full frames.
    onFrameAvailable();
}

void GstTransformFramerListener::onSpaceAvailable()
{
    GST_DEBUG_OBJECT (transform_, "Space available callback");
}

/* C linkage for GType function - required for plugin registration */
extern "C" {
    GType gst_dolby_transform_get_type(void);
}