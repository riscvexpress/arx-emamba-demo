#ifndef __FILTER_H__
#define __FILTER_H__

#include <stdint.h>
#include "ervp_image.h"
#include "ervp_matrix_op.h"

ErvpImage* apply_sobel_filter(const ErvpImage* const original, ErvpImage* preallocated);
ErvpImage* apply_sobel_filter_multi(const ErvpImage* const original, ErvpImage* preallocated, int main_core_id, int barrier_index);

ErvpImage* apply_sepia_filter(const ErvpImage* const original, ErvpImage* preallocated);
ErvpImage* apply_embossing_filter(ervp_mop_mapping_t* mop_mapping, const ErvpImage* const original, ErvpImage* preallocated);

void setup_blur_filter(int size);
ErvpImage* apply_blur_filter(ervp_mop_mapping_t* mop_mapping, const ErvpImage* const original, ErvpImage* preallocated);

#endif
