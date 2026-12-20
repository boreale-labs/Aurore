// SPDX-FileCopyrightText: 2026 Aurore contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

// <unistd.h> where it exists; on Windows (MSVC) the few calls the library
// uses from it (access with F_OK) come from <io.h>.
#ifdef _WIN32
#include <io.h>

#ifndef F_OK
#define F_OK 0
#endif
#ifndef access
#define access _access
#endif
#else
#include <unistd.h>
#endif
