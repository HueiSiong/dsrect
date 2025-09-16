#include "dsrect.h"
#include <algorithm>

#include <gst/gst.h>
#include <gst/video/video.h>

G_DEFINE_TYPE(GstDsRect, gst_dsrect, GST_TYPE_VIDEO_FILTER)

// Property IDs
enum {
  PROP_0,
  PROP_X, PROP_Y, PROP_W, PROP_H, PROP_THICKNESS,
  PROP_R, PROP_G, PROP_B, PROP_A,
  PROP_HALF, PROP_HALF_SCALE
};

// Operate on RGBA system-memory frames for simplicity
static GstStaticPadTemplate dsrect_src_template =
  GST_STATIC_PAD_TEMPLATE("src", GST_PAD_SRC, GST_PAD_ALWAYS,
    GST_STATIC_CAPS("video/x-raw,format=(string)RGBA"));

static GstStaticPadTemplate dsrect_sink_template =
  GST_STATIC_PAD_TEMPLATE("sink", GST_PAD_SINK, GST_PAD_ALWAYS,
    GST_STATIC_CAPS("video/x-raw,format=(string)RGBA"));

static void gst_dsrect_set_property(GObject* object, guint prop_id,
                                    const GValue* value, GParamSpec* pspec) {
  auto* self = GST_DSRECT(object);
  switch (prop_id) {
    case PROP_X: self->x = g_value_get_int(value); break;
    case PROP_Y: self->y = g_value_get_int(value); break;
    case PROP_W: self->width = g_value_get_int(value); break;
    case PROP_H: self->height = g_value_get_int(value); break;
    case PROP_THICKNESS: self->thickness = g_value_get_int(value); break;
    case PROP_R: self->r = (guint8)g_value_get_uint(value); break;
    case PROP_G: self->g = (guint8)g_value_get_uint(value); break;
    case PROP_B: self->b = (guint8)g_value_get_uint(value); break;
    case PROP_A: self->a = (guint8)g_value_get_uint(value); break;
    case PROP_HALF: self->half = (DsRectHalf)g_value_get_enum(value); break;
    case PROP_HALF_SCALE: self->half_scale = g_value_get_double(value); break;
    default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
  }
}

static void gst_dsrect_get_property(GObject* object, guint prop_id,
                                    GValue* value, GParamSpec* pspec) {
  auto* self = GST_DSRECT(object);
  switch (prop_id) {
    case PROP_X: g_value_set_int(value, self->x); break;
    case PROP_Y: g_value_set_int(value, self->y); break;
    case PROP_W: g_value_set_int(value, self->width); break;
    case PROP_H: g_value_set_int(value, self->height); break;
    case PROP_THICKNESS: g_value_set_int(value, self->thickness); break;
    case PROP_R: g_value_set_uint(value, self->r); break;
    case PROP_G: g_value_set_uint(value, self->g); break;
    case PROP_B: g_value_set_uint(value, self->b); break;
    case PROP_A: g_value_set_uint(value, self->a); break;
    case PROP_HALF: g_value_set_enum(value, self->half); break;
    case PROP_HALF_SCALE: g_value_set_double(value, self->half_scale); break;
    default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
  }
}

static gboolean gst_dsrect_set_info(GstVideoFilter* filter, GstCaps*,
                                    GstVideoInfo* in_info, GstCaps*,
                                    GstVideoInfo*) {
  auto* self = GST_DSRECT(filter);
  self->vinfo = *in_info;
  return TRUE;
}

// Helpers to draw lines on RGBA
static inline void hline_rgba(guint8* base, int stride, int x0, int y, int x1,
                              guint8 r, guint8 g, guint8 b, guint8 a) {
  if (y < 0) return;
  guint8* p = base + y * stride + x0 * 4;
  for (int x = x0; x < x1; ++x) { p[0]=r; p[1]=g; p[2]=b; p[3]=a; p+=4; }
}

static inline void vline_rgba(guint8* base, int stride, int x, int y0, int y1,
                              guint8 r, guint8 g, guint8 b, guint8 a) {
  if (x < 0) return;
  guint8* p = base + y0 * stride + x * 4;
  for (int y = y0; y < y1; ++y) { p[0]=r; p[1]=g; p[2]=b; p[3]=a; p+=stride; }
}

static void draw_rect_rgba(guint8* data, int stride, int W, int H,
                           int x, int y, int w, int h, int thickness,
                           guint8 r, guint8 g, guint8 b, guint8 a) {
  if (w <= 0 || h <= 0) return;
  int x0 = std::clamp(x, 0, W), y0 = std::clamp(y, 0, H);
  int x1 = std::clamp(x + w, 0, W), y1 = std::clamp(y + h, 0, H);
  if (x0 >= x1 || y0 >= y1) return;

  for (int t = 0; t < thickness; ++t) {
    if (y0 + t < H)      hline_rgba(data, stride, x0, y0 + t, x1, r,g,b,a);
    if (y1 - 1 - t >= 0) hline_rgba(data, stride, x0, y1 - 1 - t, x1, r,g,b,a);
    if (x0 + t < W)      vline_rgba(data, stride, x0 + t, y0, y1, r,g,b,a);
    if (x1 - 1 - t >= 0) vline_rgba(data, stride, x1 - 1 - t, y0, y1, r,g,b,a);
  }
}

static GstFlowReturn gst_dsrect_transform_frame_ip(GstVideoFilter* filter,
                                                   GstVideoFrame* frame) {
  auto* self = GST_DSRECT(filter);

  guint8* data = (guint8*)GST_VIDEO_FRAME_PLANE_DATA(frame, 0);
  int stride   = GST_VIDEO_FRAME_PLANE_STRIDE(frame, 0);
  int W        = GST_VIDEO_FRAME_WIDTH(frame);
  int H        = GST_VIDEO_FRAME_HEIGHT(frame);
  
  //base rect
  int rx = self->x, ry = self->y, rw = self->width, rh = self->height;
  
  //enlarge left/right half by half scale
  if (self->half != HALF_NONE && self->half_scale > 0.0) {
    int half_w  = rw / 2;
    int left_w  = half_w, right_w = rw - half_w;

    if (self->half == HALF_LEFT)  left_w  = (int)(left_w  * self->half_scale);
    if (self->half == HALF_RIGHT) right_w = (int)(right_w * self->half_scale);

    if (self->half == HALF_LEFT) {
      rw = left_w + right_w; // left edge fixed
    } else {
      int old_right = rx + rw;
      rw = left_w + right_w;
      rx = old_right - rw;   // right edge fixed
    }
  }

  draw_rect_rgba(data, stride, W, H, rx, ry, rw, rh, self->thickness,
                 self->r, self->g, self->b, self->a);
  return GST_FLOW_OK;
}

static void gst_dsrect_class_init(GstDsRectClass* klass) {
  auto* gobj = G_OBJECT_CLASS(klass);
  gobj->set_property = gst_dsrect_set_property;
  gobj->get_property = gst_dsrect_get_property;

  g_object_class_install_property(gobj, PROP_X,
    g_param_spec_int("x","X","Top-left X",0,G_MAXINT,100,(GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));
  g_object_class_install_property(gobj, PROP_Y,
    g_param_spec_int("y","Y","Top-left Y",0,G_MAXINT,100,(GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));
  g_object_class_install_property(gobj, PROP_W,
    g_param_spec_int("width","Width","Rectangle width",0,G_MAXINT,200,(GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));
  g_object_class_install_property(gobj, PROP_H,
    g_param_spec_int("height","Height","Rectangle height",0,G_MAXINT,150,(GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));
  g_object_class_install_property(gobj, PROP_THICKNESS,
    g_param_spec_int("thickness","Thickness","Border thickness (px)",1,100,4,(GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));

  g_object_class_install_property(gobj, PROP_R,
    g_param_spec_uint("r","R","Red 0..255",0,255,0,(GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));
  g_object_class_install_property(gobj, PROP_G,
    g_param_spec_uint("g","G","Green 0..255",0,255,255,(GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));
  g_object_class_install_property(gobj, PROP_B,
    g_param_spec_uint("b","B","Blue 0..255",0,255,0,(GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));
  g_object_class_install_property(gobj, PROP_A,
    g_param_spec_uint("a","A","Alpha 0..255",0,255,255,(GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));

  // Enum registration: use a static const array (no temporary)
  static const GEnumValue dsrect_half_values[] = {
    {HALF_NONE,  "NONE",  "none"},
    {HALF_LEFT,  "LEFT",  "left"},
    {HALF_RIGHT, "RIGHT", "right"},
    {0, nullptr, nullptr}
  };
  static GType half_type = g_enum_register_static("DsRectHalf", dsrect_half_values);

  g_object_class_install_property(gobj, PROP_HALF,
    g_param_spec_enum("half","Half","Which half to enlarge",half_type,HALF_NONE,
      (GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));
  g_object_class_install_property(gobj, PROP_HALF_SCALE,
    g_param_spec_double("half-scale","Half Scale","Scale factor (e.g., 1.5)",0.0,10.0,1.0,
      (GParamFlags)(G_PARAM_READWRITE|G_PARAM_STATIC_STRINGS)));

  auto* vclass = GST_VIDEO_FILTER_CLASS(klass);
  vclass->set_info = gst_dsrect_set_info;
  vclass->transform_frame_ip = gst_dsrect_transform_frame_ip;

  gst_element_class_add_static_pad_template(GST_ELEMENT_CLASS(klass), &dsrect_sink_template);
  gst_element_class_add_static_pad_template(GST_ELEMENT_CLASS(klass), &dsrect_src_template);

  gst_element_class_set_static_metadata(GST_ELEMENT_CLASS(klass),
    "dsrect","Filter/Effect/Video","Draws a configurable rectangle (RGBA, CPU)","You <you@example.com>");
}

static void gst_dsrect_init(GstDsRect* self) {
  self->x = 100; self->y = 100;
  self->width = 200; self->height = 150;
  self->thickness = 4;
  self->r = 0; self->g = 255; self->b = 0; self->a = 255;
  self->half = HALF_NONE;
  self->half_scale = 1.0;
}
