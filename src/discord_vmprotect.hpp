#pragma once

#if defined(IRIS_VMP_AUTH)
#include <VMProtectSDK.h>

// Whole-function markers use the MSVC PDB to find each function body.
#define IRIS_VMP_NOINLINE __declspec(noinline)
#define IRIS_VMP_VIRTUALIZE() VMProtectFunctionVirtualization()
#define IRIS_VMP_MUTATE() VMProtectFunctionMutation()
#else
#define IRIS_VMP_NOINLINE
#define IRIS_VMP_VIRTUALIZE() ((void)0)
#define IRIS_VMP_MUTATE() ((void)0)
#endif
