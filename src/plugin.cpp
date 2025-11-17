/* GStreamer Dolby Plugin Registration
 * Copyright (C) 2024
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gst/gst.h>

/* Include both parse and transform elements */
#include <gst/gstelement.h>
#include "gstdolbyparse.h"
#include "gstdolbytransform.h"

extern "C" {
    static gboolean
    plugin_init (GstPlugin * plugin)
    {
        gboolean ret = TRUE;

        /* Register the original parse element */
        ret &= gst_element_register (plugin, "dolbyparse", GST_RANK_PRIMARY + 1,
                                     gst_dolby_parse_get_type ());

        /* Register the new transform element */
        ret &= gst_element_register (plugin, "dolbytransform", GST_RANK_PRIMARY + 1,
                                     gst_dolby_transform_get_type ());

        return ret;
    }
}

GST_PLUGIN_DEFINE (GST_VERSION_MAJOR,
                   GST_VERSION_MINOR,
                   dolbyparse,
                   "Dolby audio parsing and transform plugins",
                   plugin_init,
                   "1.0",
                   "LGPL",
                   "gst-dolby-parse",
                   "https://github.com/example/gst-dolby-parse")
