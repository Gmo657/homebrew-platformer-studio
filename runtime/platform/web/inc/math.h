/* math.h minimal pour WebAssembly sans libc : fonctions transcendantes importées de JavaScript,
 * le reste en instructions natives wasm (builtins clang). */
#ifndef PS_WEB_MATH_H
#define PS_WEB_MATH_H
#define PS_IMPORT(n) __attribute__((import_module("env"), import_name(n)))
PS_IMPORT("sinf") float sinf(float);
PS_IMPORT("cosf") float cosf(float);
PS_IMPORT("tanf") float tanf(float);
PS_IMPORT("atan2f") float atan2f(float, float);
#define sqrtf(x)  __builtin_sqrtf(x)
#define fabsf(x)  __builtin_fabsf(x)
#define floorf(x) __builtin_floorf(x)
#define ceilf(x)  __builtin_ceilf(x)
static inline float fminf(float a, float b) { return a < b ? a : b; }
static inline float fmaxf(float a, float b) { return a > b ? a : b; }
#endif
