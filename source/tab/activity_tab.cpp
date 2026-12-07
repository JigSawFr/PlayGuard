// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/activity_tab.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <vector>

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/util/text.hpp>

#include "action/activity_import.hpp"
#include "action/export_flow.hpp"
#include "action/game_icons.hpp"
#include "action/outside_watch.hpp"
#include "action/play_data.hpp"
#include "activity/game_activity.hpp"
#include "activity/games_activity.hpp"
#include "ui/play_ui.hpp"
#include "util/activity_summary.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"

using namespace aurore::literals;

namespace
{
// Coming back to the tab (after a dialog, the sort picker …) within this time
// reuses the last read instead of walking the activity log again.
constexpr auto MAX_AGE = std::chrono::seconds(60);
constexpr size_t CARDS = 4;
constexpr float  WEEK_BAR_MAX = 56.0f;
constexpr float  SPARK_MAX = 40.0f;
// The accounts' avatars, in turn (no picture of theirs is read).
const char* const AVATARS[] = { "cadran/avatar0", "cadran/avatar1", "cadran/avatar2", "cadran/avatar3" };

// Shared by every ActivityTab (Aurore rebuilds the tab each time the
// sidebar reaches it); the play data itself is play_data's. UI thread only.
struct
{
    int account = -1;                   // index in play_data::accounts(), -1 every account
    bool account_set = false;           // `account` taken from the config, once per run
} s_cache;

// The account the tab shows, or nullptr for every account.
const PlayAccount* chosen_account()
{
    const auto& list = play_data::accounts();
    return s_cache.account >= 0 && s_cache.account < (int)list.size() ? &list[s_cache.account] : nullptr;
}

std::string account_label(const PlayAccount* a)
{
    if (!a) return "playguard/activity/account_all"_i18n;
    return a->nickname[0] ? std::string(a->nickname) : "?";
}

// Each account's play_data key, in play_data::accounts() order.
std::vector<std::string> account_keys()
{
    std::vector<std::string> keys;
    for (const auto& a : play_data::accounts()) keys.push_back(play_data::key_of(&a));
    return keys;
}

// What Activity starts on (config's activity_account): the last one shown,
// every account or one.
std::string default_label(const std::string& setting)
{
    if (setting == "last") return "playguard/activity/account_last"_i18n;
    const auto& list = play_data::accounts();
    const int i = activity_summary::start_account(setting, "", account_keys());
    return account_label(i >= 0 ? &list[i] : nullptr);
}

std::shared_ptr<const PlayStats> shown_stats()
{
    return play_data::latest(play_data::key_of(chosen_account()));
}

// Seven bars, oldest first, today last (teal); `values[k]`: k days ago.
template <typename T>
void show_bars(const std::vector<aurore::View*>& bars, const T* values, float most)
{
    uint64_t top = 0;
    for (int k = 0; k < 7; k++) top = std::max<uint64_t>(top, values[k]);
    for (size_t i = 0; i < bars.size() && i < 7; i++) {
        const uint64_t v = values[6 - i];
        bars[i]->setHeight(v && top ? std::max(4.0f, most * (float)v / (float)top) : 3.0f);
        bars[i]->setThemeColor("backgroundColor", i == 6 ? "cadran/teal_fill" : "cadran/bar");
    }
}
}   // namespace

ActivityTab::ActivityTab()
    : TabBase("xml/tab/activity.xml"), list(this)
{
    this->list.apply({ { "ac_account_default", "user" }, { "ac_games", "list" } });
    this->build_cards();
    period_chip->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "activity: period picker opened (now {})", this->period);
        this->choose_period();
        return true;
    });
    // A day-by-day file, or the other system's, into the archive.
    import_chip->registerClickAction([](aurore::View*) {
        klog::info("tab", "activity: import started");
        activity_import::start();
        return true;
    });
    // The figures to the SD card.
    export_chip->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "activity: export asked (period {}, account {})", this->period, shown_account());
        this->export_to_sd();
        return true;
    });
    this->build_chips();

    status->setSingleLine(false);
    capped->setSingleLine(false);
    note->setSingleLine(false);
    // Ⓧ reads the data again, however recent the last read.
    this->registerAction("playguard/hints/refresh"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
        klog::debug("tab", "activity: data read again (X)");
        this->pt_read = false;   // the limits too
        this->fetch(true);
        return true;
    });
    account_default->registerClickAction([this](aurore::View*) {
        // The last one shown, every account, then each account.
        const auto& accounts = play_data::accounts();
        const std::vector<std::string> keys = account_keys();
        std::vector<std::string> labels = { "playguard/activity/account_last"_i18n, account_label(nullptr) };
        for (const auto& a : accounts) labels.push_back(account_label(&a));
        const std::string& setting = config::get().activity_account;
        const int selected = setting == "last" ? 0 : activity_summary::start_account(setting, "", keys) + 2;
        ui::pick("playguard/activity/account_default"_i18n, labels, selected, [this, keys](int index) {
            klog::info("tab", "activity: start account '{}' -> choice {}", config::get().activity_account, index);
            config::get().activity_account = index == 0 ? "last" : index == 1 ? "" : keys[index - 2];
            ui::save_config();
            this->account_default->setDetailText(default_label(config::get().activity_account));
        });
        return true;
    });
    games->registerClickAction([this](aurore::View*) {
        klog::debug("tab", "activity: all games opened (period {}, account {})", this->period, s_cache.account);
        // Every game of the period, as a list or as covers, on its own screen.
        aurore::Application::pushActivity(new GamesActivity(this->period, s_cache.account));
        return true;
    });
    this->period = config::get().activity_period;
    this->listener = play_data::listen([this]() {
        if (!ui::on_top(this->getParentActivity())) {
            klog::verbose("tab", "activity: new play data while a screen is over the tab, rebuild later");
            this->stale = true;
            return;
        }
        klog::debug("tab", "activity: new play data, rebuild");
        this->rebuild();
    });
    // The account it starts on, once per run (the sidebar keeps the one chosen).
    if (!s_cache.account_set) {
        s_cache.account_set = true;
        const auto& cfg = config::get();
        s_cache.account = activity_summary::start_account(cfg.activity_account, cfg.activity_account_last, account_keys());
        klog::debug("tab", "activity: starts on account {} (setting '{}')", s_cache.account, cfg.activity_account);
    }
    // No account to choose between on a console with one (or none listed).
    ui::set_visible(account_default.getView(), play_data::accounts().size() > 1);
    account_default->setDetailText(default_label(config::get().activity_account));
    // An account not seen before (a fresh play record is a known trick).
    new_account->setSingleLine(false);
    const std::string fresh = text::join(outside_watch::new_account_lines(), "\n");
    new_account->setText(fresh);
    ui::set_visible(new_account, !fresh.empty());
    ui::set_visible(progress.getView(), false);
    this->rebuild();
}

ActivityTab::~ActivityTab()
{
    play_data::unlisten(this->listener);
}

void ActivityTab::show_account(int index)
{
    klog::info("tab", "activity: account shown {} -> {}", s_cache.account, index);
    s_cache.account = index;
    // The next run starts there, when Activity starts on the last one shown.
    auto& cfg = config::get();
    const std::string key = play_data::key_of(chosen_account());
    if (cfg.activity_account_last != key) {
        cfg.activity_account_last = key;
        ui::save_config();
    }
    this->rebuild();
    if (!play_data::fresh(play_data::key_of(chosen_account()), MAX_AGE)) this->fetch(false);
}

int ActivityTab::shown_account()
{
    return chosen_account() ? s_cache.account : -1;
}

std::shared_ptr<const PlayStats> ActivityTab::shown_data()
{
    return shown_stats();
}

void ActivityTab::refresh()
{
    perf::Timed timed("Activity refresh");   // the diagnostic report's timings
    klog::verbose("tab", "activity: refresh (period {}, account {}, stale {})", this->period, s_cache.account, this->stale);
    this->list.sync();
    cadran::set_pill("");
    // The period, as All games may have changed it.
    if (this->period != config::get().activity_period) {
        klog::debug("tab", "activity: period changed elsewhere {} -> {}", this->period, config::get().activity_period);
        this->period = config::get().activity_period;
        this->stale = true;
    }
    if (this->stale) {
        // Back on top: next frame, once Aurore has put the focus back.
        this->stale = false;
        aurore::sync(ui::guarded(this->alive, [this]() { this->rebuild(); }));
    }
    if (play_data::fresh(play_data::key_of(chosen_account()), MAX_AGE)) return;
    this->fetch(false);
}

void ActivityTab::fetch(bool shown)
{
    // A long log takes a few seconds. What is known stays on screen meanwhile
    // (the last read, this run's or the last run's), so a read of its own is
    // silent; Ⓧ, or nothing to show yet, gets the spinner.
    const bool nothing = !shown_stats();
    klog::debug("tab", "activity: read asked (spinner {}, nothing shown yet {})", shown, nothing);
    if (shown) this->spinner = true;
    if (shown || nothing) {
        ui::set_visible(progress.getView(), true);
        ui::set_visible(status, false);
    }
    play_data::fetch(chosen_account());   // one read per account at a time
}

void ActivityTab::rebuild()
{
    perf::Timed timed("Activity rebuild");   // the diagnostic report's timings
    const PlayAccount* who = chosen_account();
    const bool reading = play_data::busy(play_data::key_of(who));
    if (!reading) this->spinner = false;
    const std::shared_ptr<const PlayStats> data = shown_stats();
    if (!data) {
        klog::verbose("tab", "activity: rebuild with nothing read yet (reading {})", reading);
        // Nothing read for this account yet: no figures, not the previous ones.
        this->extra = activity_summary::Extra();
        this->history.reset();
        for (Card& c : this->cards) c.game = nullptr;
        games->setDetailText(ui::opens());
        ui::set_visible(capped, false);
        this->show_summary(nullptr);
        this->show_hours(nullptr);
        ui::set_visible(progress.getView(), reading);
        this->show_top();
        return;
    }
    const PlayStats& s = *data;
    klog::debug("tab", "activity: rebuild with {} games (truncated {}, windows ok {}, rc 0x{:x})", s.count, s.truncated, s.windows_ok, (unsigned)s.rc);
    if (R_FAILED(s.rc)) klog::error("tab", "activity: the game list could not be read, rc 0x{:x}", (unsigned)s.rc);
    this->history = play_data::history(play_data::key_of(who));
    this->extra   = activity_summary::make_extra(s, this->history.get());
    this->show_totals(s, who);

    // The games played in the chosen period: All games lists them.
    size_t played = 0;
    for (uint32_t i = 0; i < s.count; i++)
        if (activity_summary::value(s.games[i], this->period, &this->extra) > 0) played++;
    if (this->period == Year || this->period == History || this->period == AllTime)
        for (const GameStat& g : this->extra.games)
            if (activity_summary::value(g, this->period, &this->extra) > 0) played++;
    games->setDetailText(ui::opens(std::to_string(played)));
    ui::set_visible(progress.getView(), reading && this->spinner);
    // Under it: the games the read itself could not hold (PLAYSTATS_MAX),
    // which the totals above miss too.
    capped->setText(s.truncated ? aurore::getStr("playguard/activity/truncated", PLAYSTATS_MAX) : std::string());
    ui::set_visible(capped, s.truncated);

    this->show_summary(data);
    this->show_hours(data);
    this->show_status(s, played == 0);
    this->show_top();
}

// The chart of the last 7 days.
void ActivityTab::show_totals(const PlayStats& s, const PlayAccount* who)
{
    if (s.windows_ok) {
        // Every account: each day's current limit as a line (the limit is the
        // console's, not an account's). A day above it is drawn in amber.
        uint16_t limits[7];
        const PtState* timer = who ? nullptr : &this->play_timer();
        const bool with_limits = timer && timer->fw_supported && timer->valid;
        for (int k = 0; k < 7; k++) limits[k] = with_limits ? timer->day_min[s.day_wday[k] % 7] : PT_DAY_NOLIMIT;
        days->show(s, with_limits ? limits : nullptr);
    }
    ui::set_visible(days.getView(), s.windows_ok);
}

// Under All games: why it is empty, or what could not be read.
void ActivityTab::show_status(const PlayStats& s, bool none_played)
{
    const int p = this->period;
    std::string text;
    bool error = true;
    if (R_FAILED(s.rc))
        text = "playguard/activity/err_list"_i18n + " — " + ui::rc_text(s.rc);
    else if (p != AllTime && !activity_summary::period_read(s, p, &this->extra))
        text = p == Year || p == History ? "playguard/activity/err_archive"_i18n
                                         : "playguard/activity/err_log"_i18n + " — " + ui::rc_text(s.events_rc);
    else if (p == AllTime && R_FAILED(s.stats_rc))
        text = "playguard/activity/err_stats"_i18n + " — " + ui::rc_text(s.stats_rc);
    else if (none_played) {
        text  = aurore::getStr(std::format("playguard/activity/none/{}", p));
        error = false;
    }
    status->setText(text);
    status->setThemeColor("textColor", error ? "cadran/amber" : "cadran/text3");
    ui::set_visible(status, !text.empty());
}

const PtState& ActivityTab::play_timer()
{
    const auto now = std::chrono::steady_clock::now();
    if (!this->pt_read || now - this->pt_at > MAX_AGE) {
        pctl_play_timer_query(&this->pt);
        klog::verbose("tab", "activity: limits read (valid {}, firmware ok {})", this->pt.valid, this->pt.fw_supported);
        this->pt_read = true;
        this->pt_at   = now;
    }
    return this->pt;
}

void ActivityTab::show_summary(const std::shared_ptr<const PlayStats>& data)
{
    const activity_summary::Summary sum = data ? activity_summary::summarize(*data, this->period, &this->extra)
                                               : activity_summary::Summary();
    const int p = this->period;
    if (sum.known && sum.days > 0) {
        per_day->setDetailText(p == AllTime ? ui::fmt_per_day_over(sum.per_day_s, sum.days) : ui::fmt_duration(sum.per_day_s));
    }
    if (sum.known && sum.top_game)
        top->setDetailText(play_data::game_name(*sum.top_game) + " · " + ui::fmt_duration(sum.top_s));
    if (sum.known && sum.days_played >= 0)
        days_played->setDetailText(aurore::getStr("playguard/activity/summary/days_played_value", sum.days_played));
    if (sum.known && sum.busiest >= 0)
        busiest->setDetailText(aurore::getStr(std::format("cadran/days/{}", (int)data->day_wday[sum.busiest] % 7)) + " · " +
                               ui::fmt_duration(sum.busiest_s));
    if (sum.known && sum.session_s > 0) session->setDetailText(ui::fmt_duration(sum.session_s));
    ui::set_visible_all({
        { per_day.getView(), sum.known && sum.days > 0 },
        { top.getView(), sum.known && sum.top_game },
        { days_played.getView(), sum.known && sum.days_played >= 0 },
        { busiest.getView(), sum.known && sum.busiest >= 0 },
        { session.getView(), sum.known && sum.session_s > 0 },
    });
}

void ActivityTab::show_hours(const std::shared_ptr<const PlayStats>& data)
{
    const activity_summary::Hours h = data ? activity_summary::hours(*data) : activity_summary::Hours();
    if (data) hours->show(*data);
    if (h.sessions)
        sessions->setDetailText(aurore::getStr("playguard/activity/hours/sessions_value", (int)h.sessions,
                                             ui::fmt_duration(h.average_s)));
    if (h.longest_day >= 0)
        longest->setDetailText(ui::fmt_duration(h.longest_s) + " · " +
                               aurore::getStr(std::format("cadran/days/{}", (int)data->day_wday[h.longest_day] % 7)));
    if (h.busy_from >= 0)
        busy_hours->setDetailText(aurore::getStr("playguard/activity/hours/busy_value", std::format("{:02d}:00", h.busy_from),
                                               std::format("{:02d}:00", h.busy_from + 2)));
    late->setDetailText(ui::fmt_duration(h.late_s));
    ui::set_visible_all({
        { hours_header.getView(), h.known },
        { hours.getView(), h.known },
        { hours_legend.getView(), h.known },
        { sessions.getView(), h.known && h.sessions > 0 },
        { longest.getView(), h.known && h.longest_day >= 0 },
        { busy_hours.getView(), h.known && h.busy_from >= 0 },
        { late.getView(), h.known && h.sessions > 0 },
    });
}

void ActivityTab::choose_period()
{
    std::vector<std::string> labels;
    int selected = 0;
    for (int i = 0; i < activity_summary::PERIOD_COUNT; i++) {
        const int p = activity_summary::PERIODS[i];
        labels.push_back(aurore::getStr(std::format("playguard/activity/periods/{}", p)));
        if (p == this->period) selected = i;
    }
    ui::pick("playguard/activity/period"_i18n, labels, selected, [this](int index) {
        klog::info("tab", "activity: period {} -> {}", this->period, activity_summary::PERIODS[index]);
        this->period = activity_summary::PERIODS[index];
        config::get().activity_period = this->period;   // the next visit starts there
        ui::save_config();
        this->rebuild();
    });
}

void ActivityTab::build_cards()
{
    namespace kit = cadran::kit;
    // The game cards, built once, two rows of two; filled by show_top().
    aurore::Box* row = nullptr;
    for (size_t i = 0; i < CARDS; i++) {
        Card c;
        c.box = kit::card(true, true);
        c.box->setAxis(aurore::Axis::ROW);
        c.box->setAlignItems(aurore::AlignItems::CENTER);
        c.box->setPadding(14, 22, 14, 14);
        c.box->setMarginBottom(12);
        if (i % 2 == 0) c.box->setMarginRight(12);
        // The cover's well until the icon is read (breathing meanwhile), the
        // icon itself once it is.
        c.icon = new WaitingImage();
        c.icon->setWidth(60);
        c.icon->setHeight(60);
        c.icon->setCornerRadius(cadran::kit::RADIUS_ICON);
        c.icon->setThemeColor("backgroundColor", "cadran/surf2");
        c.icon->setMarginRight(16);
        c.icon->setScalingType(aurore::ImageScalingType::FIT);
        c.box->addView(c.icon);
        auto* text = new aurore::Box(aurore::Axis::COLUMN);
        text->setGrow(1.0f);
        text->setWidth(0);
        c.name = kit::label("", 19);
        c.name->setSingleLine(true);
        text->addView(c.name);
        // On two lines when a language needs them.
        auto* line = new aurore::Box(aurore::Axis::ROW);
        line->setAlignItems(aurore::AlignItems::FLEX_START);
        line->setMarginTop(4);
        c.today = new CadranDigits();
        c.today->setFontSize(15);
        c.today->setMarginTop(1);
        c.today->setMarginRight(6);
        c.today->setShrink(0);
        line->addView(c.today);
        c.rest = kit::label("", 15, "cadran/text2");
        c.rest->setGrow(1.0f);
        c.rest->setWidth(0);
        line->addView(c.rest);
        text->addView(line);
        // Against the week before, as the week's tile says it: a caret, the
        // amount and "vs last week".
        c.grew_row = new aurore::Box(aurore::Axis::ROW);
        c.grew_row->setAlignItems(aurore::AlignItems::CENTER);
        c.grew_row->setMarginTop(2);
        CadranIcon* up = kit::icon("caret-up", 14, "cadran/amber");
        up->setMarginRight(4);
        c.grew_row->addView(up);
        c.grew = kit::label("", 15, "cadran/amber");
        c.grew->setSingleLine(true);
        c.grew_row->addView(c.grew);
        c.grew_row->setVisibility(aurore::Visibility::GONE);
        text->addView(c.grew_row);
        c.box->addView(text);
        auto* spark = new aurore::Box(aurore::Axis::ROW);
        spark->setAlignItems(aurore::AlignItems::FLEX_END);
        spark->setHeight(SPARK_MAX);
        spark->setMarginLeft(12);
        for (int k = 0; k < 7; k++) {
            c.bars[k] = new aurore::Box();
            c.bars[k]->setWidth(8);
            c.bars[k]->setHeight(3);
            c.bars[k]->setCornerRadius(3);
            if (k < 6) c.bars[k]->setMarginRight(3);
            spark->addView(c.bars[k]);
        }
        c.box->addView(spark);
        if (i % 2 == 0) {
            row = new aurore::Box(aurore::Axis::ROW);
            row->setAlignItems(aurore::AlignItems::STRETCH);
            games_grid->addView(row);
        }
        row->addView(c.box);
        // The game's own screen, as All games opens it.
        c.box->registerClickAction([this, i](aurore::View*) {
            const auto data = shown_data();
            const GameStat* g = this->cards[i].game;
            klog::debug("tab", "activity: game card {} pressed (app {:016x}, data {})", i, g ? (unsigned long long)g->app_id : 0ULL, data != nullptr);
            if (!data || !g) return true;
            std::vector<unsigned char> bytes;
            if (const auto* b = game_icons::bytes(g->app_id)) bytes = *b;
            aurore::Application::pushActivity(new GameActivity(*g, data, std::move(bytes), shown_account() < 0, this->history));
            return true;
        });
        this->cards.push_back(c);
    }

    // In the games' place when none was played over the period.
    this->empty = kit::empty("gamepad");
    this->empty.text->setText("playguard/cadran/activity/empty_note"_i18n);
    this->see_all = kit::chip("playguard/cadran/activity/see_all"_i18n, 44);
    this->empty.box->setMarginBottom(12);
    this->see_all->setMarginTop(18);
    this->see_all->registerClickAction([this](aurore::View*) {
        klog::info("tab", "activity: period {} -> all time (see all)", this->period);
        this->period = AllTime;
        config::get().activity_period = AllTime;   // as the period's own picker
        ui::save_config();
        this->rebuild();
        if (this->empty.box->getVisibility() != aurore::Visibility::VISIBLE)
            aurore::Application::giveFocus(period_chip.getView());
        return true;
    });
    this->empty.box->addView(this->see_all);
    this->empty.box->setVisibility(aurore::Visibility::GONE);
    if (auto* grid_box = dynamic_cast<aurore::Box*>(games_grid->getParent())) {
        const auto& views = grid_box->getChildren();
        const auto at = std::find(views.begin(), views.end(), games_grid.getView());
        grid_box->addView(this->empty.box, at - views.begin());
    }
}

void ActivityTab::build_chips()
{
    const auto& accounts = play_data::accounts();
    // No account to choose between on a console with one (as the tab's line).
    if (accounts.size() < 2) return;
    // Many accounts go on to a second line, clear of the period and export;
    // one line keeps its place (the chips' margins taken back).
    cadran::kit::wrap(accounts_row);
    accounts_row->setMarginTop(-4);
    accounts_row->setMarginBottom(-4);
    for (int i = -1; i < (int)accounts.size(); i++) {
        auto* chip = new aurore::Box(aurore::Axis::ROW);
        chip->setAlignItems(aurore::AlignItems::CENTER);
        chip->setHeight(44);
        chip->setPadding(0, 18, 0, i < 0 ? 18 : 6);
        chip->setCornerRadius(22);
        chip->setFocusable(true);
        chip->setHideHighlightBackground(true);   // the ring alone: a chosen chip keeps its fill
        chip->setHighlightCornerRadius(22);
        chip->setMarginRight(10);
        chip->setMarginTop(4);   // apart once on two lines (up to 8 accounts)
        chip->setMarginBottom(4);
        chip->setShrink(0);
        if (i < 0) {
            chip->addView(cadran::kit::label("playguard/activity/account_all"_i18n, 16));
        } else {
            const std::string nick = accounts[i].nickname[0] ? std::string(accounts[i].nickname) : "?";
            auto* avatar = new aurore::Box(aurore::Axis::ROW);
            avatar->setWidth(32);
            avatar->setHeight(32);
            avatar->setCornerRadius(16);
            avatar->setThemeColor("backgroundColor", AVATARS[i % 4]);
            avatar->setAlignItems(aurore::AlignItems::CENTER);
            avatar->setJustifyContent(aurore::JustifyContent::CENTER);
            avatar->setMarginRight(10);
            auto* initial = new CadranDigits();
            initial->setFontSize(15);
            // The first character, whole (a nickname is UTF-8).
            size_t len = 1;
            while (len < nick.size() && (nick[len] & 0xC0) == 0x80) len++;
            initial->setText(nick.substr(0, len));
            initial->setThemeColor("textColor", "cadran/navy");   // 4.6:1 or more on every avatar colour
            avatar->addView(initial);
            chip->addView(avatar);
            aurore::Label* name = cadran::kit::label(nick, 16);
            name->setSingleLine(true);
            chip->addView(name);
        }
        chip->registerClickAction([this, i](aurore::View*) {
            klog::debug("tab", "activity: account chip {} pressed", i);
            this->show_account(i);
            return true;
        });
        accounts_row->addView(chip);
        this->chips.push_back(chip);
    }
}

void ActivityTab::show_top()
{
    perf::Timed timed("Activity top games list");   // the diagnostic report's timings
    const int who = shown_account();
    for (size_t i = 0; i < this->chips.size(); i++) {
        // The account shown: a soft fill and its ink, the hairline kept; the
        // teal ring is the focus's alone.
        const bool on = (int)i - 1 == who;
        this->chips[i]->setThemeColor("backgroundColor", on ? "cadran/teal_soft" : "cadran/surf");
        this->chips[i]->setThemeColor("borderColor", "cadran/line");
        this->chips[i]->setBorderThickness(1);
        for (aurore::View* v : this->chips[i]->getChildren())
            if (auto* l = dynamic_cast<aurore::Label*>(v)) l->setThemeColor("textColor", on ? "cadran/teal" : "cadran/text");
    }
    const int p = this->period;
    const std::string period_name = aurore::getStr(std::format("playguard/activity/periods/{}", p));
    period_label->setText(period_name);
    games_title->setText(cadran::upper("playguard/activity/section_games"_i18n + " · " + period_name));

    const auto data = shown_data();
    if (!data) {
        // Nothing read for this account yet: the tab's spinner says so.
        for (CadranDigits* v : { today_value.getView(), week_value.getView(), total_value.getView() }) v->setText("—");
        for (aurore::Label* l : { today_sub.getView(), week_sub.getView(), total_sub.getView() }) l->setText("");
        games_note->setText("playguard/activity/loading"_i18n);
        ui::set_visible(games_note, true);
        ui::set_visible(this->empty.box, false);
        for (Card& c : this->cards) ui::set_visible(c.box, false);
        return;
    }
    const PlayStats& s = *data;

    // Today: on today's limit (every account: the limit is the console's).
    const auto today = activity_summary::today_play(s);
    std::string sub = today.games == 1 ? "playguard/cadran/activity/games_one"_i18n
                                       : aurore::getStr("playguard/cadran/activity/games", today.games);
    if (who < 0) {
        const PtState& timer = this->play_timer();
        const uint16_t limit = timer.fw_supported && timer.valid ? timer.day_min[ui::today_weekday()] : PT_DAY_NOLIMIT;
        sub = (limit == PT_DAY_NOLIMIT ? "playguard/cadran/week/no_limit"_i18n
                                       : aurore::getStr("playguard/cadran/activity/on_limit", ui::fmt_limit(limit))) + " · " + sub;
    }
    today_value->setText(s.windows_ok ? ui::fmt_duration(today.total_s) : "—");
    today_sub->setText(s.windows_ok ? sub : "");

    // The last seven days, and their bars.
    const auto week = activity_summary::summarize(s, activity_summary::Week);
    week_value->setText(s.windows_ok ? ui::fmt_duration(week.total_s) : "—");
    week_sub->setText(s.windows_ok && week.days_played >= 0
                          ? aurore::getStr("playguard/activity/summary/days_played_value", week.days_played) + " · " +
                                aurore::getStr("playguard/cadran/activity/per_day", ui::fmt_duration(week.per_day_s))
                          : "");
    // Against the 7 days before, per day: more (amber), less (teal) or about
    // the same (under 5 minutes either way).
    using activity_summary::Trend;
    const auto trend = activity_summary::week_trend(s);
    if (trend.known) {
        const bool more = trend.trend == Trend::More, less = trend.trend == Trend::Less;
        ui::set_text(week_trend, more   ? aurore::getStr("playguard/cadran/activity/trend_up", ui::fmt_limit(trend.amount_min))
                                 : less ? aurore::getStr("playguard/cadran/activity/trend_down", ui::fmt_limit(trend.amount_min))
                                        : "playguard/cadran/activity/trend_same"_i18n);
        week_trend->setThemeColor("textColor", more ? "cadran/amber" : less ? "cadran/teal" : "cadran/text3");
        // Up or down said by the shape too, not by the colour alone.
        week_trend_icon->setIcon(trend.per_day_min >= 0 ? "caret-up" : "caret-down");
        week_trend_icon->setThemeColor("color", more ? "cadran/amber" : "cadran/teal");
        ui::set_visible(week_trend_icon.getView(), more || less);
    }
    ui::set_visible(week_trend_row.getView(), trend.known);
    uint64_t day_total[7];
    activity_summary::day_totals(s, day_total);
    show_bars(week_bars->getChildren(), day_total, WEEK_BAR_MAX);

    // All time, and the game most played.
    const auto all = activity_summary::summarize(s, activity_summary::AllTime, &this->extra);
    total_value->setText(all.known ? ui::fmt_duration(all.total_s) : "—");
    std::string total_text = all.known && all.top_game ? aurore::getStr("playguard/cadran/activity/top", play_data::game_name(*all.top_game)) : "";
    // What imports added to the console's total, said apart.
    if (all.known && all.imported_s)
        total_text += (total_text.empty() ? "" : "\n") + aurore::getStr("playguard/activity/imported_part", ui::fmt_duration(all.imported_s));
    total_sub->setSingleLine(false);
    total_sub->setText(total_text);

    // The games of the period, most played first.
    const std::vector<const GameStat*> ranked = activity_summary::ranked_games(s, p, &this->extra);
    klog::debug("tab", "activity: {} game(s) ranked for period {}, today {} s, week {} s", ranked.size(), p, (unsigned long long)today.total_s,
                (unsigned long long)week.total_s);
    // Unread (the line under All games says why), or nothing played: the
    // empty card says so instead of that line.
    const bool unread = R_FAILED(s.rc) || !activity_summary::period_read(s, p, &this->extra);
    const bool none   = ranked.empty() && !unread;
    ui::set_visible(games_note, false);
    ui::set_visible(this->empty.box, none);
    ui::set_visible(this->see_all, p != AllTime && all.known && all.total_s > 0);
    if (none) this->empty.title->setText(aurore::getStr(std::format("playguard/activity/none/{}", p)));
    if (aurore::View* status_view = this->getView("ac_status"); status_view && none) ui::set_visible(status_view, false);
    // Over the last 7 days, the card of the game played most more than the
    // week before says by how much (half an hour at least).
    const auto grew = activity_summary::grew_most(s, ranked, this->cards.size(), p);
    std::vector<u64> ids;
    for (size_t i = 0; i < this->cards.size(); i++) {
        Card& c = this->cards[i];
        const bool shown = i < ranked.size();
        ui::set_visible(c.box, shown);
        if (!shown) continue;
        ui::set_visible(c.grew_row, ranked[i] == grew.game);
        if (ranked[i] == grew.game)
            ui::set_text(c.grew, aurore::getStr("playguard/cadran/activity/grew", ui::fmt_duration(grew.more_s)));
        const GameStat& g = *ranked[i];
        c.app_id = g.app_id;
        c.game   = &g;
        if (g.app_id) ids.push_back(g.app_id);
        c.name->setText(play_data::game_name(g));
        c.today->setText(s.windows_ok && g.today_s ? ui::fmt_duration(g.today_s) : "—");
        c.today->setThemeColor("textColor", g.today_s ? "cadran/text" : "cadran/text3");
        // The period is the section's title: "in all" over it.
        c.rest->setText(p == Today ? "playguard/cadran/activity/card_today"_i18n
                                   : aurore::getStr("playguard/cadran/activity/card_total", ui::fmt_duration(activity_summary::value(g, p, &this->extra))));
        std::vector<aurore::View*> bars(std::begin(c.bars), std::end(c.bars));
        show_bars(bars, g.day_s, SPARK_MAX);
    }
    // A row with both its cards hidden takes no room.
    for (aurore::View* row : games_grid->getChildren()) {
        bool any = false;
        for (aurore::View* card : static_cast<aurore::Box*>(row)->getChildren()) any = any || card->getVisibility() == aurore::Visibility::VISIBLE;
        row->setVisibility(any ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
    }
    this->show_icons();
    klog::verbose("tab", "activity: {} game icon(s) asked (wanted {})", ids.size(), game_icons::wanted());
    if (!game_icons::wanted()) return;
    std::weak_ptr<bool> weak = this->alive;
    game_icons::load(ids, [this, weak]() {
        if (!weak.expired()) this->show_icons();
    });
}

void ActivityTab::show_icons()
{
    for (Card& c : this->cards) {
        bool owned = false;
        const int texture = c.app_id ? game_icons::texture(c.app_id, owned) : 0;
        // As GameCell: the flag set once the old one is replaced.
        c.icon->set_game(c.app_id);
        if (texture) c.icon->arrive(texture, owned);
        else c.icon->clear();   // another game now: not the old one's icon
    }
}

// Every game with any figure, in the order of the list on screen; minutes as
// numbers, so a spreadsheet can add them up.
void ActivityTab::export_to_sd() const
{
    // The figures on screen, or the day-by-day history kept on the SD card.
    const std::shared_ptr<const PlayStats> data = shown_stats();
    klog::debug("tab", "activity: export chooser opened (data {})", data != nullptr);
    // The figures exported are the console's: the archive has its own export.
    const int p = this->period == Year || this->period == History ? (int)AllTime : this->period;
    const PlayAccount* account = chosen_account();
    const std::vector<std::string> kinds = { "playguard/activity/export_figures"_i18n, "playguard/activity/export_daily"_i18n };
    ui::pick("playguard/activity/export_what"_i18n, kinds, 0, [data, p, account](int index) {
        klog::info("tab", "activity: export of the {} chosen (period {})", index == 0 ? "figures" : "daily archive", p);
        if (index == 0) export_stats(data, p, account);
        else export_journal();
    });
}

// Every day the archive holds, whatever the account or period on screen.
void ActivityTab::export_journal()
{
    activity_archive::JournalText text;
    text.title    = "PlayGuard — " + "playguard/activity/journal_title"_i18n;
    text.subtitle = ui::now_stamp();
    text.sheet    = "playguard/activity/journal_title"_i18n;
    text.date     = "playguard/activity/journal_date"_i18n;
    text.game     = "playguard/activity/columns/game"_i18n;
    text.id       = "playguard/activity/columns/id"_i18n;
    text.account  = "playguard/activity/journal_account"_i18n;
    text.seconds  = "playguard/activity/journal_seconds"_i18n;
    export_flow::choose_journal(text, "playguard/activity/journal_none"_i18n);
}

void ActivityTab::export_stats(std::shared_ptr<const PlayStats> data, int p, const PlayAccount* account)
{
    if (!data) {
        klog::warn("tab", "activity: export refused, nothing read yet");
        ui::notify("playguard/activity/export_not_ready"_i18n);
        return;
    }
    const std::string who = account_label(account);
    export_flow::choose("export", "activity", [data, p, who]() {
        const PlayStats& s = *data;
        activity_summary::ExportText text;
        text.title    = "PlayGuard — " + "playguard/tabs/activity"_i18n;
        text.subtitle = aurore::getStr("playguard/activity/export_subtitle", ui::time_text(s.now), who);
        if (s.truncated) text.subtitle += " · " + aurore::getStr("playguard/activity/truncated", PLAYSTATS_MAX);
        text.sheet    = "playguard/tabs/activity"_i18n;
        text.game     = "playguard/activity/columns/game"_i18n;
        text.id       = "playguard/activity/columns/id"_i18n;
        text.today    = "playguard/activity/columns/today"_i18n;
        text.week     = "playguard/activity/columns/week"_i18n;
        text.month    = "playguard/activity/columns/month"_i18n;
        text.total    = "playguard/activity/columns/total"_i18n;
        text.launches = "playguard/activity/launches"_i18n;
        text.first    = "playguard/activity/first"_i18n;
        text.last     = "playguard/activity/last"_i18n;
        text.day = [](int wday) {
            return aurore::getStr("playguard/activity/columns/day", ui::day_short(wday));
        };
        text.name = [](const GameStat& g) { return play_data::game_name(g); };
        text.time = [](uint64_t posix) { return ui::time_text(posix); };
        return activity_summary::export_table(s, p, text);
    });
}

aurore::View* ActivityTab::create()
{
    return new ActivityTab();
}
