// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore.hpp>

namespace demo
{
/// The demo's main screen under a profile that has it on a shore (`--profile horizon`,
/// cadran/ui/horizon.hpp): a made-up day of play, a download, and a game whose picture
/// is the sky over the lake. The demo's usual screens are behind +.
/// `place`: the one shown first, 0 to 2.
aurore::Activity* makeHorizon(int place = 0);

/// What the demo opens on: makeHorizon() where the profile asks for it, else the tabs.
aurore::Activity* makeMain();
} // namespace demo
