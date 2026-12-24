// SPDX-License-Identifier: GPL-3.0-or-later
//
// Opaque DirectInput types kept by the engine interfaces.
#pragma once

#include "win32_compat.h"

struct IDirectInput;
struct IDirectInputDevice;
struct IDirectInputDevice2;
using LPDIRECTINPUT = IDirectInput*;
using LPDIRECTINPUTDEVICE = IDirectInputDevice*;
using LPDIRECTINPUTDEVICE2 = IDirectInputDevice2*;
