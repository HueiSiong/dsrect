#pragma once

#include <gst/gst.h>                          //core gstreamer,GObject types and macros
#include <gst/video/gstvideofilter.h>         //format negotiation helpers
#include <gst/video/video.h>                  

G_BEGIN_DECLS

#define GST_TYPE_DSRECT (gst_dsrect_get_type())
G_DECLARE_FINAL_TYPE(GstDsRect, gst_dsrect, GST, DSRECT, GstVideoFilter)

// Which half to enlarge
typedef enum {
  HALF_NONE = 0,
  HALF_LEFT = 1,
  HALF_RIGHT = 2
} DsRectHalf;

struct _GstDsRect {
  GstVideoFilter parent;

  // Frame info
  GstVideoInfo vinfo;

  // Rectangle props
  gint x;
  gint y;
  gint width;
  gint height;
  gint thickness;

  // RGBA color
  guint8 r, g, b, a;

  // Half-scaling
  DsRectHalf half;
  gdouble    half_scale;  // e.g., 1.5 = 150% width for selected half
};

G_END_DECLS
