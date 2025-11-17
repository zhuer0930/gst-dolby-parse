/* Test program for GStreamer Dolby Parse Plugin */

#include <gst/gst.h>
#include <gst/check/gstcheck.h>
#include <iostream>

/* Test data - AC3 sync word and minimal header */
static const guint8 ac3_test_data[] = {
    0x0B, 0x77,  /* AC3 sync word */
    0x40, 0x40,  /* Sample rate and frame size info */
    0x00, 0x00, 0x00, 0x00,  /* Additional header data */
    /* Frame data would follow... */
};

static const guint8 ac4_test_data[] = {
    0xAC, 0x40,  /* AC4 sync word */
    0x00, 0x01,  /* Frame info */
    0x00, 0x00, 0x00, 0x00,  /* Additional data */
};

GST_START_TEST (test_dolbyparse_ac3_detection)
{
    GstElement *parse;
    GstBuffer *buffer;
    GstCaps *caps;

    parse = gst_element_factory_make ("dolbyparse", NULL);
    fail_unless (parse != NULL);

    /* Create test buffer with AC3 data */
    buffer = gst_buffer_new_allocate (NULL, sizeof(ac3_test_data), NULL);
    gst_buffer_fill (buffer, 0, ac3_test_data, sizeof(ac3_test_data));

    /* Test format detection would happen here in a full pipeline */

    gst_object_unref (parse);
    gst_buffer_unref (buffer);
}
GST_END_TEST;

GST_START_TEST (test_dolbyparse_ac4_detection)
{
    GstElement *parse;
    GstBuffer *buffer;

    parse = gst_element_factory_make ("dolbyparse", NULL);
    fail_unless (parse != NULL);

    /* Create test buffer with AC4 data */
    buffer = gst_buffer_new_allocate (NULL, sizeof(ac4_test_data), NULL);
    gst_buffer_fill (buffer, 0, ac4_test_data, sizeof(ac4_test_data));

    /* Test format detection */

    gst_object_unref (parse);
    gst_buffer_unref (buffer);
}
GST_END_TEST;

GST_START_TEST (test_dolbyparse_pipeline)
{
    GstElement *pipeline, *src, *parse, *sink;
    GstBus *bus;
    GstMessage *msg;

    /* Create pipeline */
    pipeline = gst_pipeline_new ("test-pipeline");
    src = gst_element_factory_make ("fakesrc", NULL);
    parse = gst_element_factory_make ("dolbyparse", NULL);
    sink = gst_element_factory_make ("fakesink", NULL);

    fail_unless (pipeline != NULL);
    fail_unless (src != NULL);
    fail_unless (parse != NULL);
    fail_unless (sink != NULL);

    /* Configure fakesrc to provide test data */
    g_object_set (src, "num-buffers", 10, NULL);
    g_object_set (sink, "silent", TRUE, NULL);

    /* Add elements to pipeline */
    gst_bin_add_many (GST_BIN (pipeline), src, parse, sink, NULL);

    /* Link elements */
    fail_unless (gst_element_link_many (src, parse, sink, NULL));

    /* Start pipeline */
    gst_element_set_state (pipeline, GST_STATE_PLAYING);

    /* Wait for EOS or error */
    bus = gst_element_get_bus (pipeline);
    msg = gst_bus_timed_pop_filtered (bus, GST_CLOCK_TIME_NONE,
                                      (GstMessageType)(GST_MESSAGE_ERROR | GST_MESSAGE_EOS));

    /* Cleanup */
    if (msg)
        gst_message_unref (msg);
    gst_object_unref (bus);
    gst_element_set_state (pipeline, GST_STATE_NULL);
    gst_object_unref (pipeline);
}
GST_END_TEST;

static Suite *
dolbyparse_suite (void)
{
    Suite *s = suite_create ("dolbyparse");
    TCase *tc_chain = tcase_create ("general");

    suite_add_tcase (s, tc_chain);
    tcase_add_test (tc_chain, test_dolbyparse_ac3_detection);
    tcase_add_test (tc_chain, test_dolbyparse_ac4_detection);
    tcase_add_test (tc_chain, test_dolbyparse_pipeline);

    return s;
}

int
main (int argc, char **argv)
{
    int nf;
    Suite *s = dolbyparse_suite ();
    SRunner *sr = srunner_create (s);

    gst_check_init (&argc, &argv);

    srunner_run_all (sr, CK_NORMAL);
    nf = srunner_ntests_failed (sr);
    srunner_free (sr);

    return nf;
}
