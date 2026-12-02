#include "ervp_printf.h"
#include "ervp_external_peri_group_api.h"
#include "ervp_core_id.h"
#include "ervp_external_peri_group_memorymap.h"
#include "platform_info.h"

#include "ervp_delay.h"
#include "ervp_image.h"
#include "ervp_image_util.h"
#include "edge_video_system.h"

#include "ervp_image.h"
#include "ervp_image_file.h"

#ifdef INCLUDE_JPEG_ENCODER
#include "jpeg_encoder.h"
#endif

const int USE_LCD = 0;

ErvpImage *vframe_out;
ErvpImage *vframe_window = NULL;

ErvpImage *tiger_image_rgb888;
ErvpImage *tiger_image_xbgr8888;

int main(void)
{
  if (EXCLUSIVE_ID == 0)
  {
    // setting
    edge_video_system_config_default_hw(0, 0, 1, USE_LCD);
    vframe_out = vframe_alloc(edge_video_system_config.image_format, edge_video_system_config.display_resolution);
    edge_video_system_register_frame(vframe_out, 0, 0);
    edge_video_system_start();

    // file
    tiger_image_rgb888 = image_file_read("tiger_small.jpg", NULL);

    // convert and copy
    // tiger_image_xbgr8888 = image_convert_format(tiger_image_rgb888, NULL, image_format);
    // image_copy(tiger_image_xbgr8888, vframe_out, 0, 0);

    // window and convert
    vframe_window = image_generate_center_window(vframe_out, tiger_image_rgb888->width, tiger_image_rgb888->height, vframe_window);
    image_convert_format(tiger_image_rgb888, vframe_window, edge_video_system_config.image_format);

    while (1)
      ;
    vom_disable();
  }
  return 0;
}
