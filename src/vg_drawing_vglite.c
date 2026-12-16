/*
 * C
 *
 * Copyright 2021-2026 MicroEJ Corp.
 * Use of this source code is governed by a BSD-style license that can be found with this software.
 *
 * Build: 7E4D1F7C
 */

/**
 * @file
 * @brief Implementation of a set of vg_drawing.h drawing functions (library MicroVG).
 * These are implementations over VGLite and the destination buffer format is the format specified
 * in the VEE port.
 *
 * This file redirects the drawings of the strings and the images to some third-party files.
 * These files don't perform the drawing themselves and let the caller do it. The drawing function
 * is specified by vg_path_vglite.c to target standard destination buffers (display buffer and all
 * MicroUI BufferedImage).
 *
 * @author MicroEJ Developer Team
 * @version 10.1.0
 */

// MISRA C:2012 rule 8.6 deviation: this file overrides weak default implementations of another Abstraction Layer
// with strong definitions. The linker keeps the strong definition, and it refuses two strong definitions.
// cppcheck-suppress-file [misra-c2012-8.6] strong override of a weak default implementation

// MISRA C:2012 rule 21.6 deviation: the logger of the VEE Port Essentials prints through VEEPORT_PRINTF, which is
// printf unless the BSP sets it.
// cppcheck-suppress-file [misra-c2012-21.6] logger of the VEE Port Essentials

// -----------------------------------------------------------------------------
// Includes
// -----------------------------------------------------------------------------

#include <inttypes.h>

#include "vg_drawing_vglite.h"
#include "ui_vglite.h"
#include "vg_path.h"
#include "vg_helper.h"
#include "vg_vglite_helper.h"
#include "vg_bvi_vglite.h"
#include "vg_vglite_log.h"
#include "ui_color.h"

// check the MicroVG and MicroUI over VGLite Abstraction Layer versions
#include "vg_version.h"
#include "ui_vglite_version.h"
#include "vg_vglite_version.h"

// cppcheck-suppress-begin [misra-c2012-5.9,misra-c2012-8.9] logger of the VEE Port Essentials
VG_VGLITE_LOG_DEFINE_MODULE()
// cppcheck-suppress-end [misra-c2012-5.9,misra-c2012-8.9]

// -----------------------------------------------------------------------------
// Defines
// -----------------------------------------------------------------------------

#if !defined(MICROVG_ABSTRACTION_LAYER_VERSION) || !defined(MINIMUM_MICROVG_ABSTRACTION_LAYER_VERSION) \
	|| (MICROVG_ABSTRACTION_LAYER_VERSION < MINIMUM_MICROVG_ABSTRACTION_LAYER_VERSION)                 \
	|| (MICROVG_ABSTRACTION_LAYER_VERSION >= (((MINIMUM_MICROVG_ABSTRACTION_LAYER_VERSION / 10000) + 1) * 10000))
#error \
	"This Abstraction Layer requires the MicroVG Abstraction Layer range given by MINIMUM_MICROVG_ABSTRACTION_LAYER_VERSION"
#endif

#if !defined(UI_VGLITE_ABSTRACTION_LAYER_VERSION) || !defined(MINIMUM_UI_VGLITE_ABSTRACTION_LAYER_VERSION) \
	|| (UI_VGLITE_ABSTRACTION_LAYER_VERSION < MINIMUM_UI_VGLITE_ABSTRACTION_LAYER_VERSION)                 \
	|| (UI_VGLITE_ABSTRACTION_LAYER_VERSION >= (((MINIMUM_UI_VGLITE_ABSTRACTION_LAYER_VERSION / 10000) + 1) * 10000))
#error \
	"This Abstraction Layer requires the MicroUI over VGLite Abstraction Layer range given by MINIMUM_UI_VGLITE_ABSTRACTION_LAYER_VERSION"
#endif

#if !defined VG_FEATURE_PATH || (defined VG_FEATURE_PATH_NONE && (VG_FEATURE_PATH == VG_FEATURE_PATH_NONE))
#error "This implementation is only compatible when VG_FEATURE_PATH is not VG_FEATURE_PATH_NONE"
#endif

/*
 * @brief Bound of the render path, in pixels, on each side of the origin.
 */
#define RENDER_PATH_BOUND (4000)

/*
 * @brief Mask of the red, green and blue components of a VGLite color.
 */
#define VGLITE_COLOR_RGB_MASK (0x00FFFFFFu)

// -----------------------------------------------------------------------------
// Private global variables
// -----------------------------------------------------------------------------

static vg_lite_path_t render_path;
static vg_lite_buffer_t *render_buffer;
static bool draw_gradient_flushed;
// whether the software premultiplied the colors of the shared gradient
static bool shared_gradient_premultiplied = false;

// -----------------------------------------------------------------------------
// Private functions
// -----------------------------------------------------------------------------

/*
 * @brief Enables or disables the GPU premultiplication, and reports an error when the GPU refuses.
 *
 * @return true when the GPU applied the change.
 */
static inline bool _set_gpu_premultiplication(bool enable) {
	vg_lite_error_t ret = (enable) ? vg_lite_enable_premultiply() : vg_lite_disable_premultiply();
	if (VG_LITE_SUCCESS != ret) {
		UI_VGLITE_IMPL_error(false, "vg_lite engine premultiply error: cannot %s the pre multiplication",
		                     (enable) ? "enable" : "disable");
	}
	return VG_LITE_SUCCESS == ret;
}

static inline DRAWING_Status _post_operation(MICROUI_GraphicsContext *gc, jint error, bool rendered) {
	DRAWING_Status ret;
	if (LLVG_SUCCESS != error) {
		ret = VG_VGLITE_HELPER_report_error(gc, error);
	} else if (rendered) {
		// start GPU operation and do not wait for it to end
		vg_lite_error_t vg_lite_error = UI_VGLITE_start_operation(true);
		if (VG_LITE_SUCCESS != vg_lite_error) {
			ret = UI_VGLITE_report_vglite_error(gc, vg_lite_error);
		} else {
			ret = DRAWING_RUNNING;
		}
	} else {
		// else: nothing has been drawn (empty drawing, out of clip, etc.) or the drawing is already performed
		ret = DRAWING_DONE;
	}
	if (DRAWING_RUNNING != ret) {
		// GPU is useless now, can be disabled. No GPU access should be done after this line
		UI_VGLITE_IMPL_notify_gpu_stop();
	}
	if (!UI_VGLITE_need_to_premultiply()) {
		// restore the GPU premultiplication
		(void)_set_gpu_premultiplication(true);
	}
	return ret;
}

/*
 * @brief Tells whether the destination of the drawing has an alpha channel.
 *
 * The formats are the VGLite formats with an alpha channel that UI_VGLITE_configure_destination() gives to a MicroUI
 * destination (ui_vglite.c of the MicroUI VGLite Abstraction Layer). Keep them in line with that conversion.
 */
static inline bool _is_render_buffer_transparent(void) {
	bool transparent;
	switch (render_buffer->format) {
	case VG_LITE_RGBA8888:
	case VG_LITE_RGBA5551:
	case VG_LITE_RGBA4444:
		transparent = true;
		break;

	default:
		transparent = false;
		break;
	}
	return transparent;
}

/*
 * @brief Sets the GPU premultiplication for one element, and tells whether the software has to premultiply its
 * colors instead.
 *
 * The state is set for each element, and never assumed from the previous one: a vector image draws several elements
 * with several blend modes in one operation, and the MicroUI Abstraction Layer changes the state too.
 *
 * When the GPU premultiplies, it also divides the result by its alpha when it writes it. On a destination with an
 * alpha channel, the pixel is then not premultiplied, unlike the pixel of a GPU that does not premultiply. The software
 * premultiplies the colors for such a destination, so that every GPU writes the same pixel.
 *
 * The destination (render_buffer) must be configured before.
 */
inline static bool _need_to_premultiply(vg_lite_blend_t blend) {
	bool need_to_premultiply = UI_VGLITE_need_to_premultiply();
	if (!need_to_premultiply) {
		bool gpu_premultiplication;
		switch (blend) {
		case VG_LITE_BLEND_NONE:
		case VG_LITE_BLEND_SRC_IN:
		case VG_LITE_BLEND_DST_IN:
		case VG_LITE_BLEND_SUBTRACT:
			gpu_premultiplication = false;
			break;

		default:
			gpu_premultiplication = !_is_render_buffer_transparent();
			break;
		}

		if (gpu_premultiplication) {
			// enable the GPU premultiplication: an element drawn before in this operation may have disabled it
			(void)_set_gpu_premultiplication(true);
		} else {
			// the software premultiplies the colors, unless the GPU cannot stop doing it
			need_to_premultiply = _set_gpu_premultiplication(false);
		}
	}
	return need_to_premultiply;
}

inline static void _update_color(vg_lite_color_t *color, vg_lite_blend_t blend) {
	if (_need_to_premultiply(blend)) {
		// premultiply color
		*color = UI_VGLITE_premultiply(*color);
	}
}

static void _update_gradient(vg_lite_linear_gradient_t *gradient, bool need_to_premultiply) {
	if (need_to_premultiply) {
		// premultiply each color
		uint32_t count = gradient->count;
		uint32_t *colors = gradient->colors;
		for (uint32_t i = 0; i < count; i++) {
			colors[i] = UI_VGLITE_premultiply(colors[i]);
		}
	}

	// update the VGLite internal image that represents the gradient
	(void)vg_lite_update_grad(gradient); // always success
}

/*
 * @brief Tells whether the shared gradient has to be prepared again before drawing an element.
 */
static inline bool _must_prepare_shared_gradient(bool is_new_gradient, bool need_to_premultiply) {
	return is_new_gradient || (need_to_premultiply != shared_gradient_premultiplied);
}

// traces the out-of-memory case before converting it
static inline jint _convert_vglite_error_to_llvg_error(vg_lite_error_t vg_lite_error) {
	jint ret;
	switch (vg_lite_error) {
	case VG_LITE_SUCCESS:
		ret = LLVG_SUCCESS;
		break;

	case VG_LITE_OUT_OF_MEMORY:
		VG_VGLITE_LOG_ERROR("%s", "VGLite command buffer: out of memory");
		ret = LLVG_OUT_OF_MEMORY;
		break;

	default:
		VG_VGLITE_LOG_ERROR("VGLite error: %" PRId32, (int32_t)vg_lite_error);
		ret = LLVG_DATA_INVALID;
		break;
	}
	return ret;
}

// VG_DRAWING_VGLITE_draw_image_element_t
static jint _draw_image_element(const vg_lite_path_t *path, vg_lite_fill_t fill_rule, const vg_lite_matrix_t *matrix,
                                vg_lite_blend_t blend, vg_lite_color_t color,
                                vg_lite_linear_gradient_t *shared_gradient, bool is_new_gradient) {
	vg_lite_error_t ret = VG_LITE_SUCCESS;
	if (NULL != shared_gradient) {
		bool need_to_premultiply = _need_to_premultiply(blend);
		if (_must_prepare_shared_gradient(is_new_gradient, need_to_premultiply)) {
			// 1- flush the previous gradient drawings because we will update the shared gradient's image
			if (!draw_gradient_flushed) {
				ret = UI_VGLITE_start_operation(false);
			}

			if (VG_LITE_SUCCESS == ret) {
				// 2- update the shared gradient's image.
				_update_gradient(shared_gradient, need_to_premultiply);
				shared_gradient_premultiplied = need_to_premultiply;
			}
		}
	}

	if (NULL == shared_gradient) {
		_update_color(&color, blend);
		// cppcheck-suppress [misra-c2012-11.8] VGLite reads the path and the matrix only, but its API takes no const
		ret = vg_lite_draw(render_buffer, (vg_lite_path_t *)path, fill_rule, (vg_lite_matrix_t *)matrix, blend, color);
	} else if (VG_LITE_SUCCESS == ret) {
		// cppcheck-suppress [misra-c2012-11.8] VGLite reads the path and the matrix only, but its API takes no const
		ret = vg_lite_draw_gradient(render_buffer, (vg_lite_path_t *)path, fill_rule, (vg_lite_matrix_t *)matrix,
		                            shared_gradient, blend);
		draw_gradient_flushed = false;
	} else {
		// UI_VGLITE_start_operation() failed: draw nothing and return its error
	}
	return _convert_vglite_error_to_llvg_error(ret);
}

// VG_FREETYPE_draw_glyph_t
static jint _draw_glyph_color(VG_PATH_HEADER_t *path, jfloat *matrix, uint32_t color, bool fill_rule_even_odd,
                              void *user_data) {
	// cppcheck-suppress [misra-c2012-11.5] the glyph renderer gives back the data of the drawer
	MICROVG_VGLITE_draw_glyph_data_t *data = (MICROVG_VGLITE_draw_glyph_data_t *)user_data;
	data->rendered = true;
	// cppcheck-suppress-begin [misra-c2012-11.3] a MicroVG matrix has the layout of a VGLite matrix
	return _convert_vglite_error_to_llvg_error(vg_lite_draw(render_buffer, VG_DRAWING_VGLITE_to_vglite_path(path),
	                                                        fill_rule_even_odd ? VG_LITE_FILL_EVEN_ODD :
	                                                        VG_LITE_FILL_NON_ZERO, (vg_lite_matrix_t *)matrix,
	                                                        data->blend, (vg_lite_color_t)color));
	// cppcheck-suppress-end [misra-c2012-11.3]
}

// VG_FREETYPE_draw_glyph_t
static jint _draw_glyph_gradient(VG_PATH_HEADER_t *path, jfloat *matrix, uint32_t color, bool fill_rule_even_odd,
                                 void *user_data) {
	(void)color;
	// cppcheck-suppress [misra-c2012-11.5] the glyph renderer gives back the data of the drawer
	MICROVG_VGLITE_draw_glyph_data_t *data = (MICROVG_VGLITE_draw_glyph_data_t *)user_data;
	data->rendered = true;
	// cppcheck-suppress-begin [misra-c2012-11.3] a MicroVG matrix has the layout of a VGLite matrix
	return _convert_vglite_error_to_llvg_error(vg_lite_draw_gradient(render_buffer,
	                                                                 VG_DRAWING_VGLITE_to_vglite_path(path),
	                                                                 fill_rule_even_odd ? VG_LITE_FILL_EVEN_ODD :
	                                                                 VG_LITE_FILL_NON_ZERO, (vg_lite_matrix_t *)matrix,
	                                                                 data->gradient, data->blend));
	// cppcheck-suppress-end [misra-c2012-11.3]
}

static DRAWING_Status _draw_string_on_circle(MICROUI_GraphicsContext *gc, const jchar *text, jint length,
                                             jint faceHandle, jfloat size, const jfloat *matrix, jint alpha, jint blend,
                                             jfloat letterSpacing, jfloat radius, jint direction) {
	DRAWING_Status ret = DRAWING_DONE;

	if (UI_VGLITE_enable_vg_lite_scissor(gc)) {
		render_buffer = UI_VGLITE_configure_destination(gc);

		// prepare color
		vg_lite_blend_t vglite_blend = VG_VGLITE_HELPER_get_blend(blend);
		vg_lite_color_t vglite_color = ((uint32_t)gc->foreground_color & VGLITE_COLOR_RGB_MASK)
		                               + ((uint32_t)alpha << COLOR_ARGB8888_ALPHA_OFFSET);
		_update_color(&vglite_color, vglite_blend);

		// prepare draw_glyph's data
		MICROVG_VGLITE_draw_glyph_data_t data;
		data.blend = vglite_blend;
		data.rendered = false;

		// draw
		jint error = VG_FREETYPE_draw_string(&_draw_glyph_color, text, length, faceHandle, size, matrix, vglite_color,
		                                     letterSpacing, radius, direction, &data);
		ret = _post_operation(gc, error, data.rendered);
	}
	// else no error: the drawing is just "not performed"

	return ret;
}

static DRAWING_Status _draw_string_on_circle_gradient(MICROUI_GraphicsContext *gc, const jchar *text, jint length,
                                                      jint faceHandle, jfloat size, const jfloat *matrix, jint alpha,
                                                      jint blend, jfloat letterSpacing, jfloat radius, jint direction,
                                                      const jint *gradientData, const jfloat *gradientMatrix) {
	DRAWING_Status ret = DRAWING_DONE;

	if (UI_VGLITE_enable_vg_lite_scissor(gc)) {
		// parepare gradient
		vg_lite_linear_gradient_t vglite_gradient;
		vg_lite_error_t vglite_error = VG_DRAWING_VGLITE_prepare_gradient(&vglite_gradient, gradientData,
		                                                                  gradientMatrix, matrix, alpha);

		if (VG_LITE_SUCCESS == vglite_error) {
			render_buffer = UI_VGLITE_configure_destination(gc);

			// create the gradient image
			vg_lite_blend_t vglite_blend = VG_VGLITE_HELPER_get_blend(blend);
			_update_gradient(&vglite_gradient, _need_to_premultiply(vglite_blend));

			// prepare draw_glyph's data
			MICROVG_VGLITE_draw_glyph_data_t data;
			data.blend = vglite_blend;
			data.gradient = &vglite_gradient;
			data.rendered = false;

			// draw
			jint error = VG_FREETYPE_draw_string(&_draw_glyph_gradient, text, length, faceHandle, size, matrix, 0,
			                                     letterSpacing, radius, direction, &data);
			ret = _post_operation(gc, error, data.rendered);

			VG_DRAWING_VGLITE_clear_gradient(&vglite_gradient);
		} else {
			ret = UI_VGLITE_report_vglite_error(gc, vglite_error);
		}
	}
	// else no error: the drawing is just "not performed"

	return ret;
}

// --------------------------------------------------------------------------------
// vg_drawing.h functions
// --------------------------------------------------------------------------------

// See the header file for the function documentation
void VG_DRAWING_initialize(void) {
	UI_VGLITE_initialize();
#if defined VG_FEATURE_BUFFERED_VECTOR_IMAGE && (VG_FEATURE_BUFFERED_VECTOR_IMAGE == 1)
	VG_BVI_VGLITE_initialize();
#endif

	VG_VGLITE_HELPER_assert_success(vg_lite_init_path(&render_path,
	                                                  (vg_lite_format_t)VG_PATH_get_path_encoder_format(),
	                                                  VG_LITE_HIGH,
	                                                  0,
	                                                  NULL,
	                                                  -RENDER_PATH_BOUND, // Left
	                                                  -RENDER_PATH_BOUND, // Top
	                                                  RENDER_PATH_BOUND, // Right
	                                                  RENDER_PATH_BOUND)); // Bottom
	render_path.path_type = VG_LITE_DRAW_FILL_PATH;
}

// --------------------------------------------------------------------------------
// vg_drawing_vglite.h functions
// --------------------------------------------------------------------------------

// See the header file for the function documentation
vg_lite_error_t VG_DRAWING_VGLITE_prepare_gradient(vg_lite_linear_gradient_t *gradient, const jint *gradient_data,
                                                   const jfloat *gradient_matrix, const jfloat *global_matrix,
                                                   int alpha) {
	const jfloat *local_gradient_matrix = VG_HELPER_check_matrix(gradient_matrix);
	return VG_VGLITE_HELPER_to_vg_lite_gradient(gradient, gradient_data, local_gradient_matrix, global_matrix, alpha);
}

/*
 * @brief vg_lite_init_grad allocates a buffer in VGLite buffer, we must free it.
 * No error even if init_grad is never called because vg_lite_clear_grad
 * checks the allocation.
 */
void VG_DRAWING_VGLITE_clear_gradient(vg_lite_linear_gradient_t *gradient) {
	VG_VGLITE_HELPER_assert_success(vg_lite_clear_grad(gradient));
}

/*
 * @brief Fills a VGLite path with RAW path data
 */
vg_lite_path_t * VG_DRAWING_VGLITE_to_vglite_path(VG_PATH_HEADER_t *p) {
	render_path.bounding_box[0] = (vg_lite_float_t)(p->bounds_xmin);
	render_path.bounding_box[1] = (vg_lite_float_t)(p->bounds_ymin);
	render_path.bounding_box[2] = (vg_lite_float_t)(p->bounds_xmax);
	render_path.bounding_box[3] = (vg_lite_float_t)(p->bounds_ymax);
	render_path.format = (vg_lite_format_t)(p->format);
	render_path.path_length = (int32_t)(p->data_size);
	render_path.path = (void *)&(((uint8_t *)p)[VG_PATH_get_path_header_size()]);
	render_path.path_changed = 1;
	return &render_path;
}

// --------------------------------------------------------------------------------
// vg_drawing_vglite.h functions
// (the function names differ according to the available number of destination formats)
// --------------------------------------------------------------------------------

// See the header file for the function documentation
DRAWING_Status VG_DRAWING_VGLITE_drawPath(MICROUI_GraphicsContext *gc, jbyte *pathData, jfloat *matrix,
                                          jint fillRule, jint blend, jint color) {
	DRAWING_Status ret = DRAWING_DONE;

	if (UI_VGLITE_enable_vg_lite_scissor(gc)) {
		render_buffer = UI_VGLITE_configure_destination(gc);

		// prepare path
		// cppcheck-suppress [misra-c2012-11.3,misra-c2012-11.8] a path starts with its header, VGLite takes no const
		vg_lite_path_t *vglite_path = VG_DRAWING_VGLITE_to_vglite_path((VG_PATH_HEADER_t *)pathData);
		vg_lite_blend_t vglite_blend = VG_VGLITE_HELPER_get_blend(blend);
		vg_lite_fill_t vglite_fill = VG_VGLITE_HELPER_get_fill_rule(fillRule);

		// prepare color
		vg_lite_color_t vglite_color = (vg_lite_color_t)color;
		_update_color(&vglite_color, vglite_blend);

		// draw
		// cppcheck-suppress [misra-c2012-11.3,misra-c2012-11.8] VGLite only reads the matrix, which has its layout
		vg_lite_error_t vglite_error = vg_lite_draw(render_buffer, vglite_path, vglite_fill, (vg_lite_matrix_t *)matrix,
		                                            vglite_blend, vglite_color);

		// post operation
		ret = UI_VGLITE_post_operation(gc, vglite_error);
	}
	// else no error: the drawing is just "not performed"

	return ret;
}

// See the header file for the function documentation
// cppcheck-suppress-begin [constParameterPointer] the signature is the one of vg_drawing.h
DRAWING_Status VG_DRAWING_VGLITE_drawGradient(MICROUI_GraphicsContext *gc, jbyte *pathData, jfloat *matrix,
                                              jint fillRule, jint alpha, jint blend, jint *gradientData,
                                              jfloat *gradientMatrix) {
	// cppcheck-suppress-end [constParameterPointer]
	DRAWING_Status ret = DRAWING_DONE;

	if (UI_VGLITE_enable_vg_lite_scissor(gc)) {
		// prepare path
		// cppcheck-suppress [misra-c2012-11.3,misra-c2012-11.8] a path starts with its header, VGLite takes no const
		vg_lite_path_t *vglite_path = VG_DRAWING_VGLITE_to_vglite_path((VG_PATH_HEADER_t *)pathData);
		vg_lite_blend_t vglite_blend = VG_VGLITE_HELPER_get_blend(blend);
		vg_lite_fill_t vglite_fill = VG_VGLITE_HELPER_get_fill_rule(fillRule);

		// prepare gradient
		vg_lite_linear_gradient_t vglite_gradient;
		vg_lite_error_t vglite_error = VG_DRAWING_VGLITE_prepare_gradient(&vglite_gradient, gradientData,
		                                                                  gradientMatrix, matrix, alpha);

		if (VG_LITE_SUCCESS == vglite_error) {
			render_buffer = UI_VGLITE_configure_destination(gc);

			// create the gradient image
			_update_gradient(&vglite_gradient, _need_to_premultiply(vglite_blend));

			// draw
			// cppcheck-suppress [misra-c2012-11.3,misra-c2012-11.8] VGLite only reads the matrix, which has its layout
			vglite_error = vg_lite_draw_gradient(render_buffer, vglite_path, vglite_fill, (vg_lite_matrix_t *)matrix,
			                                     &vglite_gradient, vglite_blend);

			// post operation
			ret = UI_VGLITE_post_operation(gc, vglite_error);
			VG_DRAWING_VGLITE_clear_gradient(&vglite_gradient);
		} else {
			ret = UI_VGLITE_report_vglite_error(gc, vglite_error);
		}
	}
	// else no error: the drawing is just "not performed"

	return ret;
}

// cppcheck-suppress-begin [constParameterPointer] the signature is the one of vg_drawing.h
DRAWING_Status VG_DRAWING_VGLITE_drawString(MICROUI_GraphicsContext *gc, jchar *text, jint length,
                                            jint faceHandle, jfloat size, jfloat *matrix, jint alpha, jint blend,
                                            jfloat letterSpacing) {
	// cppcheck-suppress-end [constParameterPointer]
	return _draw_string_on_circle(gc, text, length, faceHandle, size, matrix, alpha, blend, letterSpacing, 0.0f, 0);
}

// cppcheck-suppress-begin [constParameterPointer] the signature is the one of vg_drawing.h
DRAWING_Status VG_DRAWING_VGLITE_drawStringGradient(MICROUI_GraphicsContext *gc, jchar *text, jint length,
                                                    jint faceHandle, jfloat size, jfloat *matrix, jint alpha,
                                                    jint blend, jfloat letterSpacing, jint *gradientData,
                                                    jfloat *gradientMatrix) {
	// cppcheck-suppress-end [constParameterPointer]
	return _draw_string_on_circle_gradient(gc, text, length, faceHandle, size, matrix, alpha, blend, letterSpacing,
	                                       0.0f, 0, gradientData, gradientMatrix);
}

// cppcheck-suppress-begin [constParameterPointer] the signature is the one of vg_drawing.h
DRAWING_Status VG_DRAWING_VGLITE_drawStringOnCircle(MICROUI_GraphicsContext *gc, jchar *text, jint length,
                                                    jint faceHandle, jfloat size, jfloat *matrix, jint alpha,
                                                    jint blend, jfloat letterSpacing, jfloat radius, jint direction) {
	// cppcheck-suppress-end [constParameterPointer]
	return _draw_string_on_circle(gc, text, length, faceHandle, size, matrix, alpha, blend, letterSpacing, radius,
	                              direction);
}

// cppcheck-suppress-begin [constParameterPointer] the signature is the one of vg_drawing.h
DRAWING_Status VG_DRAWING_VGLITE_drawStringOnCircleGradient(MICROUI_GraphicsContext *gc, jchar *text, jint length,
                                                            jint faceHandle, jfloat size, jfloat *matrix,
                                                            jint alpha, jint blend, jfloat letterSpacing, jfloat radius,
                                                            jint direction, jint *gradientData,
                                                            jfloat *gradientMatrix) {
	// cppcheck-suppress-end [constParameterPointer]
	return _draw_string_on_circle_gradient(gc, text, length, faceHandle, size, matrix, alpha, blend, letterSpacing,
	                                       radius, direction, gradientData, gradientMatrix);
}

// cppcheck-suppress-begin [constParameterPointer] the signature is the one of vg_drawing.h
DRAWING_Status VG_DRAWING_VGLITE_drawImage(MICROUI_GraphicsContext *gc, void *image, jfloat *matrix,
                                           jint alpha, jlong elapsed, const float color_matrix[], jint *errno) {
	// cppcheck-suppress-end [constParameterPointer]
	DRAWING_Status ret = DRAWING_DONE;
	float width;
	float height;
	VG_DRAWING_get_image_size(image, &width, &height);

	if (UI_VGLITE_enable_vg_lite_scissor_area(gc, width, height, matrix)) {
		render_buffer = UI_VGLITE_configure_destination(gc);
		draw_gradient_flushed = true; // no drawing with gradient has been added yet
		bool rendered;
		*errno = VG_DRAWING_VGLITE_draw_image(&_draw_image_element, image, matrix, alpha, elapsed, color_matrix,
		                                      &rendered);
		ret = _post_operation(gc, *errno, rendered);
	}
	// nothing to draw

	return ret;
}

// -----------------------------------------------------------------------------
// EOF
// -----------------------------------------------------------------------------
