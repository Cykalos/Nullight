#pragma once
// NULLIGHT_VERSION comes from project(VERSION ...) in CMakeLists.txt.
#ifndef NULLIGHT_VERSION
#define NULLIGHT_VERSION "dev"
#endif
#define NL_WIDEN_(x) L##x
#define NL_WIDEN(x) NL_WIDEN_(x)
#define NULLIGHT_VERSION_W NL_WIDEN(NULLIGHT_VERSION)
