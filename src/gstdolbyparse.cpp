/* GStreamer Dolby Audio Parser Plugin
 * Copyright (C) 2024
 * Based on Dolby libFramer library
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <string.h>

#include "gstdolbyparse.h"

GST_DEBUG_CATEGORY_STATIC (gst_dolby_parse_debug);
#define GST_CAT_DEFAULT gst_dolby_parse_debug

/* Properties */
enum {
    PROP_0,
    PROP_FORMAT
};

/* Pad templates */
static GstStaticPadTemplate src_template = GST_STATIC_PAD_TEMPLATE ("src",
        GST_PAD_SRC,
        GST_PAD_ALWAYS,
        GST_STATIC_CAPS_ANY);

static GstStaticPadTemplate sink_template = GST_STATIC_PAD_TEMPLATE ("sink",
        GST_PAD_SINK,
        GST_PAD_ALWAYS,
        GST_STATIC_CAPS_ANY);

#define gst_dolby_parse_parent_class parent_class
G_DEFINE_TYPE (GstDolbyParse, gst_dolby_parse, GST_TYPE_ELEMENT);

class GstFramerListener : public dolby::Framer::Listener
{
public:
    explicit GstFramerListener(GstDolbyParse *parse) : parse_(parse) {}
    ~GstFramerListener() = default;

    void onFrameAvailable() override;
    void onDrain() override;
    void onSpaceAvailable() override;

private:
    GstDolbyParse *parse_;
};

void GstFramerListener::onFrameAvailable()
{
    GST_DEBUG_OBJECT(parse_, "Frame available from libFramer");
    const unsigned char *frame_data;
    unsigned frame_bytes;
    long long timestamp;
    unsigned int duration;

    parse_->framer->readFrame(frame_data, frame_bytes, timestamp, duration);

    if (frame_data && frame_bytes > 0) {
        // Thread-safe frame queuing instead of direct push
        std::mutex *mutex = static_cast<std::mutex*>(parse_->frame_mutex);
        std::queue<GstBuffer*> *queue = static_cast<std::queue<GstBuffer*>*>(parse_->frame_queue);
        
        std::lock_guard<std::mutex> lock(*mutex);
        
        GstBuffer *buffer = gst_buffer_new_allocate(NULL, frame_bytes, NULL);
        gst_buffer_fill(buffer, 0, frame_data, frame_bytes);
        queue->push(buffer);
        
        parse_->total_out += frame_bytes;
        GST_DEBUG_OBJECT(parse_, "Queued frame of size %u, total out %" G_GINT64_FORMAT, frame_bytes, parse_->total_out);
        
        parse_->framer->releaseFrame();
    }
}

void GstFramerListener::onDrain()
{
    GST_DEBUG_OBJECT(parse_, "Drain notification from libFramer");
    const unsigned char *frame_data;
    unsigned frame_bytes;
    long long timestamp;
    unsigned int duration;

    parse_->framer->readFrame(frame_data, frame_bytes, timestamp, duration);

    if (frame_data && frame_bytes > 0) {
        // Thread-safe frame queuing instead of direct push
        std::mutex *mutex = static_cast<std::mutex*>(parse_->frame_mutex);
        std::queue<GstBuffer*> *queue = static_cast<std::queue<GstBuffer*>*>(parse_->frame_queue);
        
        std::lock_guard<std::mutex> lock(*mutex);
        
        GstBuffer *buffer = gst_buffer_new_allocate(NULL, frame_bytes, NULL);
        gst_buffer_fill(buffer, 0, frame_data, frame_bytes);
        queue->push(buffer);
        
        parse_->total_out += frame_bytes;
        GST_DEBUG_OBJECT(parse_, "Queued drained frame of size %u, total out %" G_GINT64_FORMAT, frame_bytes, parse_->total_out);
        
        parse_->framer->releaseFrame();
    }
}

void GstFramerListener::onSpaceAvailable()
{
    GST_DEBUG_OBJECT(parse_, "Space available in libFramer");
}

/* Format enum type registration */
GType
gst_dolby_parse_format_get_type (void)
{
    static GType format_type = 0;
    static const GEnumValue format_values[] = {
        {GST_DOLBY_PARSE_FORMAT_AUTO, "Auto-detect format", "auto"},
        {GST_DOLBY_PARSE_FORMAT_AC3, "AC3/E-AC3 format", "ac3"},
        {GST_DOLBY_PARSE_FORMAT_AC4, "AC4 format", "ac4"},
        {GST_DOLBY_PARSE_FORMAT_ADTS, "ADTS format", "adts"},
        {GST_DOLBY_PARSE_FORMAT_LOAS, "LOAS format", "loas"},
        {GST_DOLBY_PARSE_FORMAT_LATM, "LATM format", "latm"},
        {GST_DOLBY_PARSE_FORMAT_MAT, "MAT format", "mat"},
        {0, NULL, NULL}
    };

    if (!format_type) {
        format_type = g_enum_register_static ("GstDolbyParseFormat", format_values);
    }
    return format_type;
}

static dolby::FramerFactory::AudioFormat
gst_dolby_parse_format_to_framer_format (GstDolbyParseFormat format)
{
    switch (format) {
    case GST_DOLBY_PARSE_FORMAT_AC3:
        return dolby::FramerFactory::E_AC3;
    case GST_DOLBY_PARSE_FORMAT_AC4:
        return dolby::FramerFactory::AC4;
    case GST_DOLBY_PARSE_FORMAT_ADTS:
        return dolby::FramerFactory::ADTS;
    case GST_DOLBY_PARSE_FORMAT_LOAS:
        return dolby::FramerFactory::LOAS;
    case GST_DOLBY_PARSE_FORMAT_LATM:
        return dolby::FramerFactory::LATM;
    case GST_DOLBY_PARSE_FORMAT_MAT:
        return dolby::FramerFactory::MAT;
    default:
        // Should not happen if format is set
        return dolby::FramerFactory::E_AC3;
    }
}

static const gchar *
gst_dolby_parse_format_to_mime (GstDolbyParseFormat format)
{
    switch (format) {
    case GST_DOLBY_PARSE_FORMAT_AC3:
        return "audio/x-ac3";
    case GST_DOLBY_PARSE_FORMAT_AC4:
        return "audio/x-ac4-raw";
    case GST_DOLBY_PARSE_FORMAT_ADTS:
        return "audio/mpeg, mpegversion=4, stream-format=adts";
    case GST_DOLBY_PARSE_FORMAT_LOAS:
        return "audio/mpeg, mpegversion=4, stream-format=loas";
    case GST_DOLBY_PARSE_FORMAT_LATM:
        return "audio/mpeg, mpegversion=4, stream-format=latm";
    case GST_DOLBY_PARSE_FORMAT_MAT:
        return "audio/x-mat";
    default:
        return NULL;
    }
}

static void gst_dolby_parse_set_property (GObject * object, guint prop_id, const GValue * value, GParamSpec * pspec);
static void gst_dolby_parse_get_property (GObject * object, guint prop_id, GValue * value, GParamSpec * pspec);
static GstFlowReturn gst_dolby_parse_chain (GstPad * pad, GstObject * parent, GstBuffer * buf);
static gboolean gst_dolby_parse_sink_event (GstPad * pad, GstObject * parent, GstEvent * event);
static GstStateChangeReturn gst_dolby_parse_change_state (GstElement *element, GstStateChange transition);
static void gst_dolby_parse_finalize (GObject *object);

static void
gst_dolby_parse_class_init (GstDolbyParseClass * klass)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
    GstElementClass *element_class = GST_ELEMENT_CLASS (klass);

    gobject_class->set_property = gst_dolby_parse_set_property;
    gobject_class->get_property = gst_dolby_parse_get_property;
    gobject_class->finalize = gst_dolby_parse_finalize;

    g_object_class_install_property (gobject_class, PROP_FORMAT,
                                     g_param_spec_enum ("format", "Format",
                                             "Audio format to parse",
                                             GST_TYPE_DOLBY_PARSE_FORMAT, GST_DOLBY_PARSE_FORMAT_AUTO,
                                             (GParamFlags) (G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));

    gst_element_class_add_static_pad_template (element_class, &sink_template);
    gst_element_class_add_static_pad_template (element_class, &src_template);

    gst_element_class_set_static_metadata (element_class,
                                           "Dolby Audio Parser", "Codec/Parser/Audio",
                                           "Parses Dolby audio streams (AC3, E-AC3, AC4, ADTS, LOAS, LATM, MAT) using libFramer",
                                           "Dolby Laboratories");

    element_class->change_state = GST_DEBUG_FUNCPTR(gst_dolby_parse_change_state);

    GST_DEBUG_CATEGORY_INIT (gst_dolby_parse_debug, "dolbyparse", 0,
                             "Dolby audio stream parser");
}

static void
gst_dolby_parse_init (GstDolbyParse * dolbyparse)
{
    dolbyparse->sinkpad = gst_pad_new_from_static_template (&sink_template, "sink");
    gst_pad_set_chain_function (dolbyparse->sinkpad, GST_DEBUG_FUNCPTR(gst_dolby_parse_chain));
    gst_pad_set_event_function (dolbyparse->sinkpad, GST_DEBUG_FUNCPTR(gst_dolby_parse_sink_event));
    GST_PAD_SET_PROXY_CAPS (dolbyparse->sinkpad);
    gst_element_add_pad (GST_ELEMENT (dolbyparse), dolbyparse->sinkpad);

    dolbyparse->srcpad = gst_pad_new_from_static_template (&src_template, "src");
    GST_PAD_SET_PROXY_CAPS (dolbyparse->srcpad);
    gst_element_add_pad (GST_ELEMENT (dolbyparse), dolbyparse->srcpad);

    dolbyparse->format = GST_DOLBY_PARSE_FORMAT_AUTO;
    dolbyparse->format_set_by_user = FALSE;
    dolbyparse->framer.reset();
    dolbyparse->listener = NULL;
    dolbyparse->adapter = gst_adapter_new ();
    dolbyparse->negotiated_caps = NULL;
    dolbyparse->pending_segment_event = NULL;
    dolbyparse->total_in = 0;
    dolbyparse->total_out = 0;
    dolbyparse->processing_frames = FALSE;
    dolbyparse->frame_mutex = new std::mutex();
    dolbyparse->frame_queue = new std::queue<GstBuffer*>();
}

static void
gst_dolby_parse_finalize (GObject *object)
{
    GstDolbyParse *dolbyparse = GST_DOLBY_PARSE (object);

    if (dolbyparse->listener) {
        delete dolbyparse->listener;
        dolbyparse->listener = NULL;
    }
    if (dolbyparse->adapter) {
        g_object_unref(dolbyparse->adapter);
        dolbyparse->adapter = NULL;
    }
    if (dolbyparse->negotiated_caps) {
        gst_caps_unref(dolbyparse->negotiated_caps);
        dolbyparse->negotiated_caps = NULL;
    }
    if (dolbyparse->pending_segment_event) {
        gst_event_unref(dolbyparse->pending_segment_event);
        dolbyparse->pending_segment_event = NULL;
    }

    // Clear frame queue
    std::queue<GstBuffer*> *queue = static_cast<std::queue<GstBuffer*>*>(dolbyparse->frame_queue);
    while (!queue->empty()) {
        GstBuffer *buffer = queue->front();
        gst_buffer_unref(buffer);
        queue->pop();
    }
    delete queue;
    dolbyparse->frame_queue = NULL;

    delete static_cast<std::mutex*>(dolbyparse->frame_mutex);
    dolbyparse->frame_mutex = NULL;

    G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gst_dolby_parse_set_property (GObject * object, guint prop_id,
                              const GValue * value, GParamSpec * pspec)
{
    GstDolbyParse *dolbyparse = GST_DOLBY_PARSE (object);

    switch (prop_id) {
    case PROP_FORMAT:
        dolbyparse->format = (GstDolbyParseFormat) g_value_get_enum (value);
        dolbyparse->format_set_by_user = (dolbyparse->format != GST_DOLBY_PARSE_FORMAT_AUTO);
        GST_INFO_OBJECT (dolbyparse, "Format set to: %d", dolbyparse->format);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
        break;
    }
}

static void
gst_dolby_parse_get_property (GObject * object, guint prop_id,
                              GValue * value, GParamSpec * pspec)
{
    GstDolbyParse *dolbyparse = GST_DOLBY_PARSE (object);

    switch (prop_id) {
    case PROP_FORMAT:
        g_value_set_enum (value, dolbyparse->format);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
        break;
    }
}

static GstFlowReturn
gst_dolby_parse_chain (GstPad * pad, GstObject * parent, GstBuffer * buf)
{
    GstDolbyParse *dolbyparse = GST_DOLBY_PARSE (parent);
    GstFlowReturn ret = GST_FLOW_OK;

    dolbyparse->total_in += gst_buffer_get_size(buf);
    GST_DEBUG_OBJECT(dolbyparse, "Received buffer of size %" G_GSIZE_FORMAT ", total in %" G_GINT64_FORMAT, gst_buffer_get_size(buf), dolbyparse->total_in);

    if (dolbyparse->format == GST_DOLBY_PARSE_FORMAT_AUTO) {
        GST_ELEMENT_ERROR(dolbyparse, STREAM, FORMAT, ("Format not set."), ("Please set the 'format' property."));
        gst_buffer_unref(buf);
        return GST_FLOW_ERROR;
    }

    if (!dolbyparse->framer) {
        dolbyparse->framer_format = gst_dolby_parse_format_to_framer_format(dolbyparse->format);
        dolbyparse->framer = dolby::FramerFactory::create(dolbyparse->framer_format);
        if (!dolbyparse->framer) {
            GST_ELEMENT_ERROR(dolbyparse, STREAM, FORMAT, ("Failed to create framer."), ("Could not create framer for format %d", dolbyparse->format));
            gst_buffer_unref(buf);
            return GST_FLOW_ERROR;
        }
        if (!dolbyparse->listener) {
            dolbyparse->listener = new GstFramerListener(dolbyparse);
        }
        dolbyparse->framer->addListener(*dolbyparse->listener);
    }

    if (!dolbyparse->negotiated_caps) {
        const gchar *mime = gst_dolby_parse_format_to_mime(dolbyparse->format);
        if (mime) {
            dolbyparse->negotiated_caps = gst_caps_from_string(mime);
            gst_pad_set_caps(dolbyparse->srcpad, dolbyparse->negotiated_caps);
            if (dolbyparse->pending_segment_event) {
                gst_pad_push_event(dolbyparse->srcpad, dolbyparse->pending_segment_event);
                dolbyparse->pending_segment_event = NULL;
            }
        }
    }

    gst_adapter_push(dolbyparse->adapter, buf);

    while (gst_adapter_available(dolbyparse->adapter) > 0 && ret == GST_FLOW_OK) {
        guint available = gst_adapter_available(dolbyparse->adapter);
        const guint8 *data = (const guint8 *)gst_adapter_map(dolbyparse->adapter, available);
        guint consumed = dolbyparse->framer->write(data, available, GST_CLOCK_TIME_NONE);
        gst_adapter_unmap(dolbyparse->adapter);

        if (consumed > 0) {
            gst_adapter_flush(dolbyparse->adapter, consumed);
        } else {
            // Framer didn't consume anything, break to avoid infinite loop
            break;
        }
    }

    // Process queued frames in streaming thread context
    {
        std::mutex *mutex = static_cast<std::mutex*>(dolbyparse->frame_mutex);
        std::queue<GstBuffer*> *queue = static_cast<std::queue<GstBuffer*>*>(dolbyparse->frame_queue);
        std::lock_guard<std::mutex> lock(*mutex);
        while (!queue->empty() && ret == GST_FLOW_OK) {
            GstBuffer *buffer = queue->front();
            queue->pop();
            // Release lock temporarily for pad push
            lock.~lock_guard();
            ret = gst_pad_push(dolbyparse->srcpad, buffer);
            new (&lock) std::lock_guard<std::mutex>(*mutex);
        }
    }

    return ret;
}

static gboolean
gst_dolby_parse_sink_event (GstPad * pad, GstObject * parent, GstEvent * event)
{
    GstDolbyParse *dolbyparse = GST_DOLBY_PARSE (parent);
    gboolean ret;

    switch (GST_EVENT_TYPE (event)) {
    case GST_EVENT_CAPS: {
        GstCaps *caps;
        gst_event_parse_caps (event, &caps);
        GST_INFO_OBJECT(dolbyparse, "Received caps: %" GST_PTR_FORMAT, caps);
        // We don't do anything with sink caps, just pass them on
        ret = gst_pad_push_event (dolbyparse->srcpad, event);
        break;
    }
    case GST_EVENT_SEGMENT:
        if (!dolbyparse->negotiated_caps) {
            if (dolbyparse->pending_segment_event) {
                gst_event_unref(dolbyparse->pending_segment_event);
            }
            dolbyparse->pending_segment_event = gst_event_ref(event);
            ret = TRUE;
        } else {
            ret = gst_pad_push_event(dolbyparse->srcpad, event);
        }
        gst_event_unref(event);
        break;
    case GST_EVENT_EOS:
        if (dolbyparse->framer) {
            dolbyparse->framer->drain();
        }
        // Flush all remaining frames in queue before sending EOS
        {
            std::mutex *mutex = static_cast<std::mutex*>(dolbyparse->frame_mutex);
            std::queue<GstBuffer*> *queue = static_cast<std::queue<GstBuffer*>*>(dolbyparse->frame_queue);
            std::lock_guard<std::mutex> lock(*mutex);
            while (!queue->empty()) {
                GstBuffer *buffer = queue->front();
                queue->pop();
                // Release lock temporarily for pad push
                lock.~lock_guard();
                gst_pad_push(dolbyparse->srcpad, buffer);
                new (&lock) std::lock_guard<std::mutex>(*mutex);
            }
        }
        ret = gst_pad_push_event (dolbyparse->srcpad, event);
        break;
    default:
        ret = gst_pad_event_default (pad, parent, event);
        break;
    }
    return ret;
}

static GstStateChangeReturn
gst_dolby_parse_change_state (GstElement *element, GstStateChange transition)
{
    GstDolbyParse *dolbyparse = GST_DOLBY_PARSE (element);
    GstStateChangeReturn ret;

    switch (transition) {
    case GST_STATE_CHANGE_PAUSED_TO_READY:
        if (dolbyparse->framer) {
            dolbyparse->framer.reset();
        }
        gst_adapter_clear(dolbyparse->adapter);
        if (dolbyparse->pending_segment_event) {
            gst_event_unref(dolbyparse->pending_segment_event);
            dolbyparse->pending_segment_event = NULL;
        }
        break;
    default:
        break;
    }

    ret = GST_ELEMENT_CLASS (parent_class)->change_state (element, transition);
    if (ret == GST_STATE_CHANGE_FAILURE)
        return ret;

    switch (transition) {
    case GST_STATE_CHANGE_READY_TO_PAUSED:
        // re-create listener if it was deleted
        if (!dolbyparse->listener) {
            dolbyparse->listener = new GstFramerListener(dolbyparse);
        }
        break;
    default:
        break;
    }

    return ret;
}
