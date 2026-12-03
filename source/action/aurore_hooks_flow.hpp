// aurore_hooks_flow — what PlayGuard plugs into Aurore's hooks (docs/hooks.md
// of the library):
//   - notice_sink: every toast is written to the journal (module "toast",
//     Debug), then shown as usual: the hook takes nothing over.
//   - Profiler::addCounter and Inspector::addPanel, developer mode only:
//     the textures kept, their memory and the remote link's orders waiting,
//     read each frame the profiler measures; and a "PlayGuard" panel under
//     the inspector's details (the screen on top, the link, the caches with
//     atlas resets and icon files, the screens stacked).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

namespace aurore_hooks_flow
{

// Once, before the first screen (the toasts of the start-up are logged too).
void install();

// The developer mode's switch: plugs the counters and the panel in, or
// unplugs them. At start-up and whenever the mode changes.
void apply();

}   // namespace aurore_hooks_flow
