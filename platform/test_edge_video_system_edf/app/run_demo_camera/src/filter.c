#include <stddef.h>

#include "filter.h"
#include "ervp_math.h"
#include "ervp_image_util.h"
#include "ervp_assert.h"
#include "ervp_printf.h"
#include "ervp_round_int.h"
#include "ervp_core_id.h"
#include "ervp_multicore_synch.h"
#include "ervp_malloc.h"
#include "ervp_matrix_op.h"
#include "ervp_special_matrix_op.h"

static volatile ErvpImage *sobel_filter_buffer = NULL;
static volatile ErvpImage *allocated = NULL;

static const int SOBEL_BUFFER_FORMAT = IMAGE_FMT_Y_ONLY;
static const int SOBEL_RESULT_FORMAT = IMAGE_FMT_Y_ONLY;

static int is_buffer_valid(const ErvpImage *const original, const ErvpImage *const buffer)
{
  int valid = 0;
  if (!image_is_same_size(original, buffer))
    ;
  else if (buffer->format != SOBEL_BUFFER_FORMAT)
    ;
  else
    valid = 1;
  return valid;
}

static void setup_buffer(const ErvpImage *const original)
{
  if (sobel_filter_buffer == NULL)
  {
    if (allocated == NULL)
      allocated = image_alloc(original->width, original->height, SOBEL_BUFFER_FORMAT);
    else if (!is_buffer_valid(original, allocated))
    {
      image_free(allocated);
      allocated = image_alloc(original->width, original->height, SOBEL_BUFFER_FORMAT);
    }
    sobel_filter_buffer = allocated;
  }
  else
  {
    assert(is_buffer_valid(original, sobel_filter_buffer));
  }
}

static void release_buffer()
{
  sobel_filter_buffer = NULL;
}

static void calculate_gradients_for_single_pixel(ErvpImage *result, int row_index, int col_index)
{
  uint8_t before_row[4];
  uint8_t current_row[4];
  uint8_t after_row[4];
  int gradients_x, gradients_y;
  int gradients;
  switch (sobel_filter_buffer->format)
  {
  case IMAGE_FMT_Y_ONLY:
  {
    before_row[0] = *((uint8_t *)image_get_pixel_addr(sobel_filter_buffer, 0, row_index - 1, col_index - 1));
    before_row[1] = *((uint8_t *)image_get_pixel_addr(sobel_filter_buffer, 0, row_index - 1, col_index));
    before_row[2] = *((uint8_t *)image_get_pixel_addr(sobel_filter_buffer, 0, row_index - 1, col_index + 1));
    current_row[0] = *((uint8_t *)image_get_pixel_addr(sobel_filter_buffer, 0, row_index, col_index - 1));
    current_row[1] = *((uint8_t *)image_get_pixel_addr(sobel_filter_buffer, 0, row_index, col_index));
    current_row[2] = *((uint8_t *)image_get_pixel_addr(sobel_filter_buffer, 0, row_index, col_index + 1));
    after_row[0] = *((uint8_t *)image_get_pixel_addr(sobel_filter_buffer, 0, row_index + 1, col_index - 1));
    after_row[1] = *((uint8_t *)image_get_pixel_addr(sobel_filter_buffer, 0, row_index + 1, col_index));
    after_row[2] = *((uint8_t *)image_get_pixel_addr(sobel_filter_buffer, 0, row_index + 1, col_index + 1));
  }
  break;
  default:
    assert(0);
  }

  gradients_x = 0;
  gradients_x += (+(((int)before_row[0])));
  gradients_x += (-(((int)before_row[2])));
  gradients_x += (+(((int)current_row[0]) << 1));
  gradients_x += (-(((int)current_row[2]) << 1));
  gradients_x += (+(((int)after_row[0])));
  gradients_x += (-(((int)after_row[2])));
  gradients_y = 0;
  gradients_y += (+(((int)before_row[0])));
  gradients_y += (+(((int)before_row[1]) << 1));
  gradients_y += (+(((int)before_row[2])));
  gradients_y += (-(((int)after_row[0])));
  gradients_y += (-(((int)after_row[1]) << 1));
  gradients_y += (-(((int)after_row[2])));
  gradients = CLIP_UINT08(math_root_uint(gradients_x * gradients_x + gradients_y * gradients_y, 2));
  // gradients = (gradients_x+gradients_y)>>1;
  *((uint8_t *)image_get_pixel_addr(result, 0, row_index, col_index)) = gradients;
}

static void calculate_gradients_multi(ErvpImage *result, int num_thread)
{
  int hs, he, ws, we;
  int num_thread_rd = round_down_power2(num_thread);
  if (num_thread_rd < 4)
  {
    switch (EXCLUSIVE_ID)
    {
    case 0:
    {
      hs = 0;
      he = result->height;
      ws = 0;
      we = result->width;
    }
    break;
    }
  }
  else
  {
    switch (EXCLUSIVE_ID)
    {
      int height_half;
      int width_half;
      height_half = round_down_int(result->height >> 1, DATA_ALIGN_SIZE);
      width_half = round_down_int(result->width >> 1, DATA_ALIGN_SIZE);
    case 0:
    {
      hs = 0;
      he = height_half;
      ws = 0;
      we = width_half;
    }
    break;
    case 1:
    {
      hs = 0;
      he = height_half;
      ws = width_half;
      we = result->width;
    }
    break;
    case 2:
    {
      hs = height_half;
      he = result->height;
      ws = 0;
      we = width_half;
    }
    break;
    case 3:
    {
      hs = height_half;
      he = result->height;
      ws = width_half;
      we = result->width;
    }
    break;
    }
  }
  for (int i = hs; i < he; i++)
    for (int j = ws; j < we; j++)
      calculate_gradients_for_single_pixel(result, i, j);
}

ErvpImage *apply_sobel_filter(const ErvpImage *const original, ErvpImage *preallocated)
{
  ErvpImage *result;
  assert(original != NULL);
  if (preallocated == NULL)
  {
    result = image_alloc(original->width, original->height, SOBEL_RESULT_FORMAT);
  }
  else
  {
    result = preallocated;
    assert(image_is_same_size(original, preallocated));  // size
    assert(preallocated->format == SOBEL_RESULT_FORMAT); // format
  }
  if (original->format == SOBEL_BUFFER_FORMAT)
    sobel_filter_buffer = original;
  else
  {
    setup_buffer(original);
    image_convert_grayscale(original, sobel_filter_buffer);
  }
  calculate_gradients_multi(result, 1);
  release_buffer();
  return result;
}

volatile ErvpImage *apply_sobel_filter_multi_result;

ErvpImage *apply_sobel_filter_multi(const ErvpImage *const original, ErvpImage *preallocated, int main_core_id, int barrier_index)
{
  if (EXCLUSIVE_ID == main_core_id)
  {
    assert(original != NULL);
    if (preallocated == NULL)
    {
      apply_sobel_filter_multi_result = image_alloc(original->width, original->height, SOBEL_RESULT_FORMAT);
    }
    else
    {
      apply_sobel_filter_multi_result = preallocated;
      assert(image_is_same_size(original, preallocated));  // size
      assert(preallocated->format == SOBEL_RESULT_FORMAT); // format
    }
    if (original->format == SOBEL_BUFFER_FORMAT)
      sobel_filter_buffer = original;
    else
    {
      setup_buffer(original);
      image_convert_grayscale(original, sobel_filter_buffer);
    }
    flush_cache();
  }
  reach_and_pass_barrier(barrier_index, NUM_CORE);
  calculate_gradients_multi(apply_sobel_filter_multi_result, NUM_CORE);
  flush_cache();
  reach_and_pass_barrier(barrier_index, NUM_CORE);
  if (EXCLUSIVE_ID == main_core_id)
    release_buffer();
  reach_and_pass_barrier(barrier_index, NUM_CORE);
  return apply_sobel_filter_multi_result;
}

// 0.393 0.769 0.189
// 0.349 0.686 0.168
// 0.272 0.534 0.131

ErvpImage *apply_sepia_filter(const ErvpImage *const original, ErvpImage *preallocated)
{
  ErvpImage *result;
  result = image_convert_format(original, preallocated, IMAGE_FMT_RGB_888_PLANE);
  for (int i = 0; i < result->height; i++)
  {
    uint8_t *p_rgb888_r = image_get_row_base(result, 0, i);
    uint8_t *p_rgb888_g = image_get_row_base(result, 1, i);
    uint8_t *p_rgb888_b = image_get_row_base(result, 2, i);
    for (int j = 0; j < result->width; j++)
    {
      int r, g, b;
      r = p_rgb888_r[j];
      g = p_rgb888_g[j];
      b = p_rgb888_b[j];
      p_rgb888_r[j] = CLIP_UINT08(0.393 * r + 0.769 * g + 0.189 * b);
      p_rgb888_g[j] = CLIP_UINT08(0.349 * r + 0.686 * g + 0.168 * b);
      p_rgb888_b[j] = CLIP_UINT08(0.272 * r + 0.534 * g + 0.131 * b);
    }
  }
  return result;
}

static char sobel_x[3][3] = {
    {-1, 0, 1},
    {-2, 0, 2},
    {-1, 0, 1}};

static char sobel_y[3][3] = {
    {1, 2, 1},
    {0, 0, 0},
    {-1, -2, -1}};

static char scharr_x[3][3] = {
    {3, 10, 3},
    {0, 0, 0},
    {-3, -10, -3}};

static char scharr_y[3][3] = {
    {3, 0, -3},
    {10, 0, -10},
    {3, 0, -3}};

static ErvpMatrixInfo sobel_x_filter;
static ErvpMatrixInfo sobel_y_filter;
static ErvpMatrixInfo scharr_x_filter;
static ErvpMatrixInfo scharr_x_filter;

static void __attribute__((constructor)) construct_edge_filter()
{
  matrix_generate_info(MATRIX_DATATYPE_SINT08, 3, 3, sobel_x, &sobel_x_filter);
  matrix_generate_info(MATRIX_DATATYPE_SINT08, 3, 3, sobel_y, &sobel_y_filter);
  matrix_generate_info(MATRIX_DATATYPE_SINT08, 3, 3, scharr_x, &scharr_x_filter);
  matrix_generate_info(MATRIX_DATATYPE_SINT08, 3, 3, scharr_y, &scharr_x_filter);
}

ErvpImage *apply_edge_filer(ervp_mop_mapping_t *mop_mapping, const ErvpImage *const original, ErvpImage *preallocated)
{
  ErvpImage *result;
  ErvpMatrixInfo *x_filter = &sobel_x_filter;
  ErvpMatrixInfo *y_filter = &sobel_y_filter;
  ErvpImage *grayscale = image_convert_grayscale(original, NULL);
  ErvpImage *sum_x = image_filter(mop_mapping, grayscale, x_filter, NULL);
  ErvpImage *sum_y = image_filter(mop_mapping, grayscale, y_filter, NULL);
  return NULL;
}

static char embossing_kernel[3][3] = {
    {-2, -1, 0},
    {-1, 1, 1},
    {0, 1, 2}};

static ErvpMatrixInfo embossing_filter;

static void __attribute__((constructor)) construct_embossing_filter()
{
  matrix_init_info(MATRIX_DATATYPE_SINT08, 3, 3, embossing_kernel, &embossing_filter);
}

ErvpImage *apply_embossing_filter(ervp_mop_mapping_t *mop_mapping, const ErvpImage *const original, ErvpImage *preallocated)
{
  ErvpImage *plane;
  ErvpImage *result;
  plane = image_convert_format(original, preallocated, IMAGE_FMT_RGB_888_PLANE);
  result = image_filter(mop_mapping, plane, &embossing_filter, NULL);
  return result;
}

static ErvpMatrixInfo *blur_filter = NULL;

void setup_blur_filter(int size)
{
  if (blur_filter != NULL)
    free(blur_filter);
  blur_filter = matrix_alloc(MATRIX_DATATYPE_FLOAT32, size, size);
  float scalar_value = (1.0 / (size * size));
  matrix_fill_float_sw(blur_filter, scalar_value);
}

ErvpImage *apply_blur_filter(ervp_mop_mapping_t *mop_mapping, const ErvpImage *const original, ErvpImage *preallocated)
{
  assert(blur_filter != NULL);
  ErvpImage *plane;
  ErvpImage *result;
  plane = image_convert_format(original, preallocated, IMAGE_FMT_RGB_888_PLANE);
  result = image_filter(mop_mapping, plane, blur_filter, NULL);
  return result;
}
