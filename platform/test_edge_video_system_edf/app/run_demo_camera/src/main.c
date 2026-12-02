#include "ervp_printf.h"
#include "ervp_printf_section.h"
#include "ervp_external_peri_group_api.h"
#include "ervp_core_id.h"
#include "ervp_external_peri_group_memorymap.h"
#include "platform_info.h"

#include "ervp_delay.h"
#include "ervp_image.h"
#include "ervp_image_util.h"
#include "edge_video_system.h"
#include "ervp_matrix_op.h"

#include "filter.h"

#ifdef INCLUDE_JPEG_ENCODER
#include "jpeg_encoder.h"
#endif

const int USE_LCD = 0;

ErvpImage *vframe_out;
ErvpImage *vframe_window;
ErvpImage *vframe_window_p1;
ErvpImage *vframe_window_p2;
ErvpImage *vframe_window_p3;
ErvpImage *vframe_window_p4;

ErvpImage *captured = NULL;
ErvpImage *captured_resized = NULL;
ErvpImage *captured_plane = NULL;
ErvpImage *captured_filtered = NULL;

ErvpImage *vframe_window_rgb565;
ErvpImage *image_to_export;

#define ENABLE_SEPIA 1
#define ENABLE_EMBOSSING 1
#define ENABLE_BLUR 1

int main(void)
{
  if (EXCLUSIVE_ID == 0)
  {
    ervp_mop_mapping_t *mop_mapping = matrix_op_mapping_alloc();

    // setting
    edge_video_system_config_default_hw(1, 0, 1, USE_LCD);
    edge_video_system_start();

    // capture
    captured = edge_video_system_capture_ms(3000);
    delay_ms(500);

    // reinit
    vframe_out = edge_video_system_get_undisplayed_vframe_in();
    image_clear(vframe_out, 0);
    flush_cache();
    edge_video_system_change_vframe_out(vframe_out);

    vframe_window = image_generate_center_window(vframe_out, captured->width, captured->height, NULL);
    vframe_window_p1 = image_generate_window(vframe_out, (captured->width >> 1), (captured->height >> 1), 0, 0, NULL);
    vframe_window_p2 = image_generate_window(vframe_out, (captured->width >> 1), (captured->height >> 1), 0, (captured->width >> 1), NULL);
    vframe_window_p3 = image_generate_window(vframe_out, (captured->width >> 1), (captured->height >> 1), (captured->height >> 1), 0, NULL);
    vframe_window_p4 = image_generate_window(vframe_out, (captured->width >> 1), (captured->height >> 1), (captured->height >> 1), (captured->width >> 1), NULL);

    // resize
    printf_section(1, "raw");
    captured_resized = image_resize(captured, vframe_out->width >> 1, vframe_out->height >> 1, NULL);
    captured_plane = image_convert_format(captured_resized, NULL, IMAGE_FMT_RGB_888_PLANE);
    image_copy(captured_resized, vframe_window_p1, 0, 0);
    flush_cache();

    if (ENABLE_SEPIA)
    {
      printf_section(1, "sepia filter");
      captured_filtered = apply_sepia_filter(captured_plane, NULL);
      image_convert_format(captured_filtered, vframe_window_p2, edge_video_system_config.image_format);
      flush_cache();
    }

    if (ENABLE_EMBOSSING)
    {
      printf_section(1, "embossing filter");
      captured_filtered = apply_embossing_filter(mop_mapping, captured_plane, NULL);
      image_convert_format(captured_filtered, vframe_window_p3, edge_video_system_config.image_format);
      flush_cache();
    }

    if (ENABLE_BLUR)
    {
      printf_section(1, "blur filter");
      setup_blur_filter(3);
      captured_filtered = apply_blur_filter(mop_mapping, captured_plane, NULL);
      image_convert_format(captured_filtered, vframe_window_p4, edge_video_system_config.image_format);
      flush_cache();
    }
    printf_section(1, "image compression");
    vframe_window_rgb565 = image_convert_format(vframe_window, 0, IMAGE_FMT_RGB_565_PACKED);
#if 1
#ifdef INCLUDE_JPEG_ENCODER
    flush_cache();
    image_to_export = jpegenc_convert_image(vframe_window_rgb565, 0);
    image_file_write(image_to_export, "compressed.jpg", 0);
#else
    image_to_export = image_convert_format(vframe_window_rgb565, 0, IMAGE_FMT_BMP);
    image_file_write(image_to_export, "uncompressed.bmp", 0);
#endif
    fakefile_prepare_dump();
#else
#ifdef INCLUDE_JPEG_ENCODER
    flush_cache();
    image_to_export = jpegenc_convert_image(vframe_window_rgb565, 0);
#else
    image_to_export = image_convert_format(vframe_window, 0, IMAGE_FMT_BMP);
#endif
    image_prepare_dump(image_to_export);
#endif

    while (1)
      ;
    vom_disable();
  }
  return 0;
}
