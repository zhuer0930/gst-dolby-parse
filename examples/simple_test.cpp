/* Simple test program to demonstrate the Dolby Parse plugin */

#include <gst/gst.h>
#include <iostream>
#include <fstream>

static gboolean
bus_call (GstBus *bus, GstMessage *msg, gpointer data)
{
    GMainLoop *loop = (GMainLoop *) data;

    switch (GST_MESSAGE_TYPE (msg)) {
    case GST_MESSAGE_EOS:
        g_print ("End of stream\n");
        g_main_loop_quit (loop);
        break;

    case GST_MESSAGE_ERROR: {
        gchar  *debug;
        GError *error;

        gst_message_parse_error (msg, &error, &debug);
        g_free (debug);

        g_printerr ("Error: %s\n", error->message);
        g_error_free (error);

        g_main_loop_quit (loop);
        break;
    }

    case GST_MESSAGE_STATE_CHANGED: {
        GstState old_state, new_state;
        gst_message_parse_state_changed (msg, &old_state, &new_state, NULL);
        if (GST_MESSAGE_SRC (msg) == GST_OBJECT (data)) {
            g_print ("Pipeline state changed from %s to %s\n",
                     gst_element_state_get_name (old_state),
                     gst_element_state_get_name (new_state));
        }
        break;
    }

    default:
        break;
    }

    return TRUE;
}

static void
on_pad_added (GstElement *element, GstPad *pad, gpointer data)
{
    GstPad *sinkpad;
    GstElement *decoder = (GstElement *) data;

    /* We can now link this pad with the decoder sink pad */
    g_print ("Dynamic pad created, linking parser to decoder\n");

    sinkpad = gst_element_get_static_pad (decoder, "sink");
    gst_pad_link (pad, sinkpad);
    gst_object_unref (sinkpad);
}

int
main (int argc, char *argv[])
{
    GMainLoop *loop;
    GstElement *pipeline, *source, *parser, *decoder, *conv, *sink;
    GstBus *bus;
    guint bus_watch_id;

    /* Initialize GStreamer */
    gst_init (&argc, &argv);

    loop = g_main_loop_new (NULL, FALSE);

    /* Check input arguments */
    if (argc != 2) {
        g_printerr ("Usage: %s <media file>\n", argv[0]);
        return -1;
    }

    /* Create gstreamer elements */
    pipeline = gst_pipeline_new ("dolby-player");
    source   = gst_element_factory_make ("filesrc",       "file-source");
    parser   = gst_element_factory_make ("dolbyparse",    "dolby-parser");
    decoder  = gst_element_factory_make ("avdec_ac3",     "ac3-decoder");
    conv     = gst_element_factory_make ("audioconvert",  "converter");
    sink     = gst_element_factory_make ("autoaudiosink", "audio-output");

    if (!pipeline || !source || !parser || !decoder || !conv || !sink) {
        g_printerr ("One element could not be created. Exiting.\n");
        return -1;
    }

    /* Set up the pipeline */
    g_object_set (G_OBJECT (source), "location", argv[1], NULL);

    /* Add a message handler */
    bus = gst_pipeline_get_bus (GST_PIPELINE (pipeline));
    bus_watch_id = gst_bus_add_watch (bus, bus_call, loop);
    gst_object_unref (bus);

    /* Add all elements into the pipeline */
    gst_bin_add_many (GST_BIN (pipeline),
                      source, parser, decoder, conv, sink, NULL);

    /* Link the elements together */
    gst_element_link (source, parser);
    gst_element_link (parser, decoder);
    gst_element_link (decoder, conv);
    gst_element_link (conv, sink);

    /* Note that the parser will create a pad dynamically when it detects
     * the format, so we need to connect to the "pad-added" signal */
    g_signal_connect (parser, "pad-added", G_CALLBACK (on_pad_added), decoder);

    /* Set the pipeline to "playing" state*/
    g_print ("Now playing: %s\n", argv[1]);
    gst_element_set_state (pipeline, GST_STATE_PLAYING);

    /* Iterate */
    g_print ("Running...\n");
    g_main_loop_run (loop);

    /* Out of the main loop, clean up nicely */
    g_print ("Returned, stopping playback\n");
    gst_element_set_state (pipeline, GST_STATE_NULL);

    g_print ("Deleting pipeline\n");
    gst_object_unref (GST_OBJECT (pipeline));
    g_source_remove (bus_watch_id);
    g_main_loop_unref (loop);

    return 0;
}
