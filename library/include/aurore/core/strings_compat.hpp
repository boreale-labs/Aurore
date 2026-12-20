// SPDX-FileCopyrightText: 2026 Aurore contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

// <strings.h> where it exists; MSVC has no such header, its names for
// strcasecmp and strncasecmp are _stricmp and _strnicmp (in <string.h>).
#ifdef _MSC_VER
#include <string.h>

#ifndef strcasecmp
#define strcasecmp _stricmp
#endif
#ifndef strncasecmp
#define strncasecmp _strnicmp
#endif
#else
#include <strings.h>
#endif
