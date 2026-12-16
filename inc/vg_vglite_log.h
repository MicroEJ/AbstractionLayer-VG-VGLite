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
 * @brief Log macros of the MicroVG over VGLite Abstraction Layer.
 * @author MicroEJ Developer Team
 * @version 10.1.0
 */

#ifndef VG_VGLITE_LOG_H
#define VG_VGLITE_LOG_H

#include "vg_vglite_configuration.h"
#include "ui_log.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Name of the MicroVG over VGLite log module: a C identifier, not a string.
 */
#ifndef VG_VGLITE_LOG_MODULE_NAME
#define VG_VGLITE_LOG_MODULE_NAME microvg_vglite
#endif

/**
 * @brief Defines the log module, once in the Abstraction Layer, in its main source file.
 */
#define VG_VGLITE_LOG_DEFINE_MODULE() UI_LOG_DEFINE(VG_VGLITE_LOG_MODULE_NAME, VG_VGLITE_LOG_LEVEL)

/**
 * @brief Declares the log module, once at the top of each other source file that logs.
 */
#define VG_VGLITE_LOG_DECLARE_MODULE() UI_LOG_DECLARE(VG_VGLITE_LOG_MODULE_NAME, VG_VGLITE_LOG_LEVEL)

/**
 * @brief Logs an error. The format has no trailing newline.
 */
#if VG_VGLITE_LOG_LEVEL >= 1U
#define VG_VGLITE_LOG_ERROR(...) UI_LOG_ERROR_PRINT(VG_VGLITE_LOG_MODULE_NAME, __VA_ARGS__)
#else
#define VG_VGLITE_LOG_ERROR(...)
#endif

/**
 * @brief Logs a warning. The format has no trailing newline.
 */
#if VG_VGLITE_LOG_LEVEL >= 2U
#define VG_VGLITE_LOG_WARNING(...) UI_LOG_WARNING_PRINT(VG_VGLITE_LOG_MODULE_NAME, __VA_ARGS__)
#else
#define VG_VGLITE_LOG_WARNING(...)
#endif

/**
 * @brief Logs an informative message. The format has no trailing newline.
 */
#if VG_VGLITE_LOG_LEVEL >= 3U
#define VG_VGLITE_LOG_INFO(...) UI_LOG_INFO_PRINT(VG_VGLITE_LOG_MODULE_NAME, __VA_ARGS__)
#else
#define VG_VGLITE_LOG_INFO(...)
#endif

/**
 * @brief Logs a debug message. The format has no trailing newline.
 */
#if VG_VGLITE_LOG_LEVEL >= 4U
#define VG_VGLITE_LOG_DEBUG(...) UI_LOG_DEBUG_PRINT(VG_VGLITE_LOG_MODULE_NAME, __VA_ARGS__)
#else
#define VG_VGLITE_LOG_DEBUG(...)
#endif

#ifdef __cplusplus
}
#endif

#endif // VG_VGLITE_LOG_H
