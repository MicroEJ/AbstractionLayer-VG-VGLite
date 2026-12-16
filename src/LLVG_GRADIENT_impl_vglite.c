/*
 * C
 *
 * Copyright 2024-2026 MicroEJ Corp.
 * Use of this source code is governed by a BSD-style license that can be found with this software.
 */

/*
 * @file
 * @brief MicroVG library low level API over VGLite.
 * @author MicroEJ Developer Team
 * @version 10.1.0
 */

// -----------------------------------------------------------------------------
// Includes
// -----------------------------------------------------------------------------

#include <math.h>
#include <string.h>

#include <LLVG_GRADIENT_impl.h>

#include "vg_configuration.h"
#include "mej_math.h"
#include "vg_helper.h"
#include "vg_vglite_helper.h"
#include "ui_util.h"

// -----------------------------------------------------------------------------
// Configuration check
// -----------------------------------------------------------------------------

#if defined(VG_FEATURE_GRADIENT) && defined(VG_FEATURE_GRADIENT_FULL) && \
	(VG_FEATURE_GRADIENT != VG_FEATURE_GRADIENT_FULL)
#error "This implementation is only compatible with VG_FEATURE_GRADIENT_FULL"
#endif

// -----------------------------------------------------------------------------
// Defines
// -----------------------------------------------------------------------------

#define MICROVG_GRADIENT_HEADER_SIZE (sizeof(MICROVG_GRADIENT_HEADER_t) / sizeof(uint32_t))
#define MICROVG_GRADIENT_MIN_STOPS (2)
#define MICROVG_GRADIENT_WORDS_PER_STOP (2u)

// -----------------------------------------------------------------------------
// LLVG_GRADIENT_impl.h functions
// -----------------------------------------------------------------------------

// See the header file for the function documentation
jint LLVG_GRADIENT_IMPL_initializeGradient(jint *jgradient, jint length, const jint *colors, jint count,
                                           const jfloat *positions, jfloat xStart, jfloat yStart, jfloat xEnd,
                                           jfloat yEnd) {
	jint ret;
	// cppcheck-suppress [misra-c2012-11.3] a MicroVG gradient starts with its header
	MICROVG_GRADIENT_HEADER_t *gradient = (MICROVG_GRADIENT_HEADER_t *)jgradient;
	uint32_t expectedLength = MICROVG_GRADIENT_HEADER_SIZE +
	                          ((uint32_t)MAX(count, MICROVG_GRADIENT_MIN_STOPS) * MICROVG_GRADIENT_WORDS_PER_STOP);

	if ((uint32_t)length >= expectedLength) {
		// fill header
		float angle = RAD_TO_DEG(atan2f(yEnd - yStart, xEnd - xStart));
		float l = sqrtf(powf(xEnd - xStart, 2) + powf(yEnd - yStart, 2));

		gradient->x = xStart;
		gradient->y = yStart;
		gradient->angle = angle;
		gradient->length = l;

		gradient->count = (uint32_t)MAX(count, 2);
		gradient->colors_offset = MICROVG_GRADIENT_HEADER_SIZE;
		gradient->positions_offset = MICROVG_GRADIENT_HEADER_SIZE + gradient->count;

		jint *colors_addr = &jgradient[gradient->colors_offset];
		// cppcheck-suppress [misra-c2012-11.3] the positions of a gradient follow its header as 32-bit words
		uint32_t *positions_addr = &((uint32_t *)gradient)[gradient->positions_offset];

		if (count < 2) {
			// missing some colors: create a gradient to prevent unknown behavior at drawing time
			// use same spec than image generator: use the same color for positions 0 and 1
			jint color = (count < 1) ? 0 /* fully transparent */ : colors[0];
			colors_addr[0] = color;
			colors_addr[1] = color;
			positions_addr[0] = 0u;
			positions_addr[1] = (VGLITE_GRADIENT_SIZE - 1u);
		} else {
			// fill colors
			(void)memcpy(colors_addr, colors, (size_t)count * sizeof(jint));

			// fill positions
			for (uint32_t p = 0; p < gradient->count; p++) {
				float position = positions[p] * ((float)VGLITE_GRADIENT_SIZE - 1.0f);
				positions_addr[p] = (uint32_t)position;
			}
		}

		ret = LLVG_SUCCESS;
	} else {
		// the given array is too small
		ret = expectedLength;
	}
	return ret;
}

// -----------------------------------------------------------------------------
// EOF
// -----------------------------------------------------------------------------
