/*
 * C
 *
 * Copyright 2026 MicroEJ Corp.
 * Use of this source code is governed by a BSD-style license that can be found with this software.
 *
 * Build: 7E4D1F7C
 */

/**
 * @file
 * @brief Minimum versions of the MicroVG Abstraction Layer and of the MicroUI over VGLite Abstraction Layer this
 * Abstraction Layer requires.
 * @author MicroEJ Developer Team
 * @version 10.1.0
 */

#ifndef VG_VGLITE_VERSION_H
#define VG_VGLITE_VERSION_H

#ifdef __cplusplus
extern "C" {
#endif

// -----------------------------------------------------------------------------
// Constants
// -----------------------------------------------------------------------------

/**
 * @brief Version of this MicroVG over VGLite Abstraction Layer, as MAJOR * 10000 + MINOR * 100 + PATCH.
 */
#define VG_VGLITE_ABSTRACTION_LAYER_VERSION 100100

/**
 * @brief Minimum version of the MicroVG Abstraction Layer this Abstraction Layer requires, as
 * MAJOR * 10000 + MINOR * 100 + PATCH.
 *
 * This Abstraction Layer accepts a MicroVG Abstraction Layer from this version up to the next major
 * version, excluded.
 */
#define MINIMUM_MICROVG_ABSTRACTION_LAYER_VERSION 80100

/**
 * @brief Minimum version of the MicroUI over VGLite Abstraction Layer this Abstraction Layer requires, as
 * MAJOR * 10000 + MINOR * 100 + PATCH.
 *
 * This Abstraction Layer accepts a MicroUI over VGLite Abstraction Layer from this version up to the next major
 * version, excluded.
 */
#define MINIMUM_UI_VGLITE_ABSTRACTION_LAYER_VERSION 110100

// -----------------------------------------------------------------------------
// EOF
// -----------------------------------------------------------------------------

#ifdef __cplusplus
}
#endif

#endif // VG_VGLITE_VERSION_H
