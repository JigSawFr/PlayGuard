// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/notices.hpp"
#include "action/notices_internal.hpp"
#include "core/fw_policy.h"

#include <algorithm>
#include <aurore.hpp>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <map>
#include <sys/statvfs.h>

#include <aurore/cadran/util/text.hpp>

#include "action/shared_bell_logic.hpp"
#include "app.hpp"
#include "core/sim_env.h"
#include "ui/play_ui.hpp"
#include "util/klog.hpp"
#include "util/config.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace notices
{

using namespace detail;

namespace
{

notice_logic::Store s_store;

struct Act
{

    std::string           label;
    std::function<void()> run;
};
std::map<std::string, Act> s_actions;
// What each entry the parent may ignore is about (set's `print`).
std::map<std::string, std::string> s_prints;

std::map<int, std::function<void()>> s_listeners;
int s_next_listener = 1;

}   // namespace

namespace detail
{

// The bell as the other Boréale homebrews see it, written off the UI thread
// when it changed (action/shared_bell_logic).
void write_shared_bell()
{

    std::vector<shared_bell_logic::Entry> entries;
    for (const auto& item : s_store.visible())
        entries.push_back({ item.id, item.level == Level::Action, item.title, item.detail, notice_logic::tab_of(item.id) });
    const std::string file = shared_bell_logic::file(paths::sd_root());
    const std::string lang = aurore::Application::getLocale();
    const std::string nro = app::self_path();
    ui::write_later("shared bell", [entries, lang, nro, file]() {
        std::string before;
        paths::read_file(file, before);
        const std::string text = shared_bell_logic::text(entries, lang, nro, before, (int64_t)std::time(nullptr));
        if (text.empty()) return;
        std::string why = "cannot make its folder";
        if (!paths::ensure_dir(file.substr(0, file.rfind('/'))) || !paths::atomic_write(file, text, &why))
            aurore::Logger::warning("shared bell: {} not saved: {}", file, why);
    }, file);
}
}

namespace
{


void tell_listeners()
{
    // A copy: a listener may unlisten (a screen closing).
    const auto listeners = s_listeners;
    for (const auto& l : listeners) l.second();
}

void changed()
{

    write_shared_bell();
    tell_listeners();
}

// What the other Boréale homebrews have to do or failed, as their files say
// now (Preferences › Notifications › Other homebrews): read again by the
// sweep, the listeners told when it changed.
int s_others = 0;

}   // namespace

namespace detail
{
// The count itself reads the other homebrews' files: not on the UI thread at
// start-up (read_others), where only its result is applied.
int read_others(bool enabled, const std::string& locale)
{
    int count = 0;
    if (enabled)
        for (const auto& other : shared_bell_logic::others(paths::sd_root(), locale, (int64_t)std::time(nullptr)))
            for (const auto& n : other.notices) count += n.attention;
    return count;
}
}


namespace detail
{

void apply_others(int count)
{

    if (count == s_others) return;
    s_others = count;
    tell_listeners();
}
}


namespace detail
{
void count_others()
{
    apply_others(read_others(config::get().notices_others, aurore::Application::getLocale()));
}
}


namespace detail
{

std::string open_label(const char* tab)
{

    return aurore::getStr("playguard/notices/open_tab", aurore::getStr(std::string("playguard/tabs/") + tab));
}
}

namespace
{


// Preferences › Notifications: whether the kind of entry `id` is shown.
bool shown_kind(const std::string& id)
{

    const auto& cfg = config::get();
    notice_logic::Shown shown;
    shown.system = cfg.notices_system;
    shown.summary = cfg.notices_summary;
    shown.reminders = cfg.notices_reminders;
    return notice_logic::shown_kind(id, shown);
}

bool was_read(const std::string& key)
{

    const auto& read = config::get().notices_read;
    return std::ranges::contains(read, key);
}

// Ignored or counted, as config.json says today (30 days gone by, the PIN
// changed). True when what the bell shows changed.
bool recheck_ack(const std::string& id)
{

    if (!notice_logic::ackable(id)) return false;
    const auto& cfg = config::get();
    auto it = s_prints.find(id);
    const std::string print = it == s_prints.end() ? "" : it->second;
    if (notice_logic::ack_holds(cfg.notices_acked, id, print, ui::today_date(), cfg.notices_ack_remind))
        return s_store.ack(id);
    return s_store.unack(id);
}

}   // namespace

namespace detail
{
void recheck_acks()
{
    bool moved = false;
    for (const char* id : { "pin_weak", "pin_lock_off", "alarm_off", "sd_space" }) moved |= recheck_ack(id);
    if (moved) changed();
}
}

namespace
{

// The entry's in s_store.visible() and ignored(), with its action.
Entry entry_of(const notice_logic::Item& item)
{
    Entry e;
    e.item = item;
    auto it = s_actions.find(item.id);
    if (it != s_actions.end()) {
        e.action_label = it->second.label;
        e.action       = it->second.run;
    }
    return e;
}

// Free space on the SD card, bytes; false when it cannot be read. On the
// desktop build, PLAYGUARD_SIM_SD_FREE_MB only (the computer's disk says
// nothing about a console).
bool sd_free(uint64_t* bytes)
{

#ifndef __SWITCH__
    const long long mb = sim_env_int("PLAYGUARD_SIM_SD_FREE_MB", -1, 0, 1LL << 40);
    if (mb < 0) return false;
    *bytes = (uint64_t)mb << 20;
    return true;
#else
    struct statvfs st;
    if (statvfs(paths::sd_root().c_str(), &st) != 0) return false;
    *bytes = (uint64_t)st.f_bavail * st.f_frsize;
    return true;
#endif
}

// sd_free(), asked again at most once a minute, or after a backup written
// (sd_written()): Today refreshes every 5 s.
notice_logic::Every s_free_every(60 * 1000);
bool                s_free_known = false;
uint64_t            s_free_bytes = 0;

}   // namespace

namespace detail
{
void forget_free()
{
    s_free_every.forget();
}

bool sd_free_kept(uint64_t* bytes)
{

    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now().time_since_epoch()).count();
    if (s_free_every.due(now)) {
        s_free_known = sd_free(&s_free_bytes);
        s_free_every.taken(now);
    }
    *bytes = s_free_bytes;
    return s_free_known;
}
}


namespace detail
{

// One entry that is there while `on`, gone otherwise.
void toggle(bool on, const std::string& id, Level level, const std::string& title, const std::string& detail,
            const std::string& action_label, std::function<void()> action,
            const std::string& print)
{
    if (on) set(id, level, title, detail, action_label, action, print);
    else clear(id);
}
}


namespace detail
{
// The same for an entry the parent may ignore: when what it is about was
// read (`known`) and is fine, it is fixed (resolved(): its "ignored" goes,
// so it is told again if it comes back); otherwise toggle().
void toggle_or_resolve(bool known, bool on, const std::string& id, Level level, const std::string& title,
                       const std::string& detail, const std::string& action_label,
                       std::function<void()> action, const std::string& print)
{

    if (known && !on) resolved(id);
    else toggle(on, id, level, title, detail, action_label, action, print);
}
}


void set(const std::string& id, Level level, const std::string& title, const std::string& detail,
         const std::string& action_label, std::function<void()> action, const std::string& print)
{
    if (!shown_kind(id)) {
        clear(id);
        return;
    }
    s_actions[id] = Act{ action ? action_label : "", action };
    s_prints[id] = print;
    bool moved = s_store.set(id, level, title, detail);
    // Read at an earlier start, with the same text: still read.
    if (level == Level::Info && s_store.has(id) && was_read(notice_logic::read_key(id, title, detail))) moved |= s_store.dismiss(id);
    // Ignored at an earlier start, about the same: still ignored.
    if (level == Level::Action) moved |= recheck_ack(id);
    if (moved) changed();
}

void clear(const std::string& id)
{
    s_actions.erase(id);
    s_prints.erase(id);
    if (s_store.clear(id)) changed();
}

void resolved(const std::string& id)
{

    clear(id);
    if (notice_logic::ack_forget(config::get().notices_acked, id)) ui::save_config();
}

void dismiss(const std::string& id)
{

    // Its text, for the key remembered in config.json.
    std::string title, detail;
    for (const auto& item : s_store.visible())
        if (item.id == id) title = item.title, detail = item.detail;
    if (!s_store.dismiss(id)) return;
    auto& read = config::get().notices_read;
    // One key per entry: an older text of it goes.
    std::erase_if(read, [&id](const std::string& k) { return text::starts_with(k, id + ":"); });
    read.push_back(notice_logic::read_key(id, title, detail));
    if (read.size() > 48) read.erase(read.begin(), read.end() - 48);
    ui::save_config();
    changed();
}

void dismiss_all()
{

    for (const auto& item : s_store.visible())
        if (item.level == Level::Info) dismiss(item.id);
}

void acknowledge(const std::string& id)
{

    if (!s_store.ack(id)) return;
    auto& acked = config::get().notices_acked;
    notice_logic::ack_forget(acked, id);
    acked.push_back(notice_logic::ack_key(id, s_prints[id], ui::today_date()));
    if (acked.size() > 16) acked.erase(acked.begin(), acked.end() - 16);
    ui::save_config();
    aurore::Logger::info("notices: {} ignored", id);
    changed();
}

void reactivate(const std::string& id)
{

    if (!s_store.unack(id)) return;
    notice_logic::ack_forget(config::get().notices_acked, id);
    ui::save_config();
    aurore::Logger::info("notices: {} counted again", id);
    changed();
}

void apply_preferences()
{
    for (const auto& item : s_store.visible())
        if (!shown_kind(item.id)) clear(item.id);
    recheck_acks();   // the reminder after 30 days turned on or off
    sweep();
}

std::vector<Entry> list()
{
    std::vector<Entry> out;
    for (const auto& item : s_store.visible()) out.push_back(entry_of(item));
    return out;
}

std::vector<Entry> ignored()
{

    std::vector<Entry> out;
    for (const auto& item : s_store.ignored()) out.push_back(entry_of(item));
    return out;
}

std::string ignored_until(const std::string& id)
{
    const auto& cfg = config::get();
    auto it = s_prints.find(id);
    return notice_logic::ack_until(cfg.notices_acked, id, it == s_prints.end() ? "" : it->second,
                                   cfg.notices_ack_remind);
}

int action_count()
{
    return s_store.action_count();
}

int others_count()
{

    return s_others;
}

int info_count()
{
    return s_store.info_count();
}

int console_count()
{

    return s_store.console_count();
}

int bell_count()
{
    return s_store.unread_count() + s_others;
}

int tabbed_count()
{

    return s_store.tabbed_count();
}

int tab_count(const std::string& tab)
{
    return s_store.tab_count(tab);
}

int count_of(const std::vector<std::string>& ids)
{

    return s_store.count_of(ids);
}

std::string reason_of(const std::vector<std::string>& ids)
{
    const std::string id = s_store.first_of(ids);
    if (id.empty()) return "";
    return aurore::getStr("playguard/notices/short/" + id);
}

void sd_written()
{

    detail::forget_free();
}

int listen(std::function<void()> fn)
{
    const int id = s_next_listener++;
    s_listeners[id] = std::move(fn);
    return id;
}

void unlisten(int id)
{

    s_listeners.erase(id);
}


}   // namespace notices
