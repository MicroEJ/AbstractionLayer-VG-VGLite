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
 * @brief MicroEJ MicroVG library low level API: implementation over VGLite. Provides the level of the log
 * module of the implementation.
 * @author MicroEJ Developer Team
 * @version 10.1.0
 */

#ifndef VG_VGLITE_CONFIGURATION_H
#define VG_VGLITE_CONFIGURATION_H

#ifdef __cplusplus
extern "C" {
#endif

// -----------------------------------------------------------------------------
// Includes
// -----------------------------------------------------------------------------

// Include VEE Port User configuration file
#if defined __has_include
	#if __has_include("veeport_configuration.h")
		#include "veeport_configuration.h"
	#endif // __has_include("veeport_configuration.h")
#else
// Ensure 'veeport_configuration.h' exists in your project for custom configurations.
	#include "veeport_configuration.h"
#endif // defined __has_include

// -----------------------------------------------------------------------------
// Log Options
// -----------------------------------------------------------------------------

/**
 * @brief Level of the MicroVG over VGLite log module: one of the VEEPORT_LOGGER_LEVEL_* values of the VEE Port
 * Essentials logger.
 */
#ifndef VG_VGLITE_LOG_LEVEL
#define VG_VGLITE_LOG_LEVEL 2
#endif

// -----------------------------------------------------------------------------
// EOF
// -----------------------------------------------------------------------------

#ifdef __cplusplus
}
#endif

#endif // VG_VGLITE_CONFIGURATION_H
