// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/aurore_hooks_flow.hpp"

#include <aurore.hpp>
#include <aurore/core/cache_helper.hpp>
#include <aurore/core/hook_types.hpp>
#include <aurore/core/inspector.hpp>
#include <aurore/core/profiler.hpp>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include "action/frame_stats_flow.hpp"
#include "action/sync_flow.hpp"
#include "kit_app.hpp"
#include "ui/app_hooks.hpp"
#include "util/klog.hpp"

namespace aurore_hooks_flow
{

namespace
{
aurore::HookToken              s_notices;
std::vector<aurore::HookToken> s_dev;   // the counters and the panel: developer mode only

double textures()
{
    return (double)aurore::TextureCache::instance().getSize();
}

double texture_kb()
{
    return (double)aurore::TextureCache::instance().getTotalBytes() / 1024.0;
}

double atlas_resets()
{
    return (double)nvgDebugGetAtlasResets(aurore::Application::getNVGContext());
}

double icon_files()
{
    const auto& stats = ui::app_hooks::get().icon_cache_stats;
    uint64_t files = 0, bytes = 0;
    return stats && stats(&files, &bytes) ? (double)files : 0.0;
}

double orders_waiting()
{
    return (double)sync_flow::status().pending;
}

double screens_stacked()
{
    return (double)aurore::Application::getActivitiesStack().size();
}

std::string link_line()
{
    const sync_flow::Status st = sync_flow::status();
    if (!st.enabled) return "link: off";
    return std::format("link: {}{}, {} order(s) waiting", st.agent ? "agent" : "app", st.running || st.agent ? "" : " (stopped)",
                       st.pending);
}

std::string caches_line()
{
    auto& cache = aurore::TextureCache::instance();
    return std::format("textures {} ({} KB), atlas resets {}, icon files {}", cache.getSize(), cache.getTotalBytes() / 1024,
                       (int64_t)atlas_resets(), (int64_t)icon_files());
}

void draw_panel(const aurore::Inspector::PanelContext& ctx)
{
    const std::string lines[] = { "screen: " + frame_stats_flow::screen(), link_line(), caches_line(),
                                  std::format("screens stacked: {}", (int)screens_stacked()) };
    float y = ctx.y;
    nvgFillColor(ctx.vg, nvgRGB(220, 220, 220));
    for (const std::string& line : lines) {
        nvgText(ctx.vg, ctx.x, y, line.c_str(), nullptr);
        y += 15.0f;
    }
}
}   // namespace

void install()
{
    // The toasts, for the journal: a parent who says "it said something and
    // went" has the words in the Journal. Not taken over: the toast is made.
    s_notices = aurore::hooks().notice_sink.subscribe([](const aurore::Notice& notice) -> std::optional<bool> {
        klog::debug("toast", "{}", notice.text);
        return std::nullopt;
    });
    klog::debug("hooks", "toasts go to the journal (notice_sink)");
}

void apply()
{
    const bool on = app::dev_mode();
    if (on == !s_dev.empty()) return;
    s_dev.clear();
    if (on) {
        s_dev.push_back(aurore::Profiler::addCounter("textures", textures));
        s_dev.push_back(aurore::Profiler::addCounter("texture memory", texture_kb, "KB"));
        s_dev.push_back(aurore::Profiler::addCounter("link orders waiting", orders_waiting));
        s_dev.push_back(aurore::Inspector::addPanel("PlayGuard", { 4 }, draw_panel));
    }
    klog::debug("hooks", "profiler counters and inspector panel {}", on ? "on" : "off");
}

}   // namespace aurore_hooks_flow
