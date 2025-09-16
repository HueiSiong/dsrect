#include <gst/gst.h>
#include "dsrect.h"

#ifndef PACKAGE
#define PACKAGE "dsrect"
#endif

static gboolean dsrect_plugin_init(GstPlugin* plugin) {
  return gst_element_register(plugin, "dsrect", GST_RANK_NONE, GST_TYPE_DSRECT);
}

//wrap the plugin definition in extern C so the symbol name is not mangled, (for error on could not find plugin entry point)
extern "C" {
GST_PLUGIN_DEFINE(
  GST_VERSION_MAJOR,
  GST_VERSION_MINOR,
  dsrect,
  "Rectangle drawing filter",
  dsrect_plugin_init,
  "1.0",
  "LGPL",
  PACKAGE,
  "https://example.com"
)
}
