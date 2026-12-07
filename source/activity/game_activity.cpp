// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/game_activity.hpp"

#include <format>
#include <string>
#include <vector>

#include "action/play_data.hpp"
#include "action/rating_flow.hpp"
#include "action/rating_logic.hpp"
#include "ui/play_ui.hpp"
#include "util/activity_summary.hpp"
#include "util/perf.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

GameActivity::GameActivity(GameStat shown, std::shared_ptr<const PlayStats> play_stats, std::vector<unsigned char> cover,
                           bool all_accounts, std::shared_ptr<const activity_history::History> archive)
    : game(shown), stats(std::move(play_stats)), history(std::move(archive)), icon_bytes(std::move(cover)),
      every_account(all_accounts)
{
}

void GameActivity::onContentAvailable()
{
    klog::debug("game", "GameActivity: opened");
    perf::Timed timed("Game screen open");   // the diagnostic report's timings
    accounts_note->setSingleLine(false);
    const std::string na = "cadran/common/unavailable"_i18n;
    const GameStat& g = this->game;

    name->setText(play_data::game_name(g));
    if (!this->icon_bytes.empty()) icon->setImageFromMem(this->icon_bytes.data(), (int)this->icon_bytes.size());
    else ui::set_visible(icon.getView(), false);

    const bool windows = this->stats && this->stats->windows_ok;
    ui::set_visible(days.getView(), windows);
    if (windows) days->show(g.day_s, this->stats->day_wday);
    today->setDetailText(windows ? ui::fmt_duration(g.today_s) : na);
    week->setDetailText(windows ? ui::fmt_duration(g.week_s) : na);
    // The console's total, and what imports added to it, said apart.
    const activity_history::Totals archived = this->history ? this->history->figures(g.app_id, g.name) : activity_history::Totals();
    if (archived.imported_s)
        total->setDetailText(aurore::getStr("playguard/activity/total_imported", ui::fmt_duration((g.totals_ok ? g.total_s : 0) + archived.imported_s),
                                            ui::fmt_duration(archived.imported_s)));
    else
        total->setDetailText(g.totals_ok ? ui::fmt_duration(g.total_s) : na);
    this->show_months();
    launches->setDetailText(g.totals_ok ? std::to_string(g.launches) : na);
    first->setDetailText(g.totals_ok && g.first_played ? ui::time_text(g.first_played) : "—");
    last->setDetailText(g.totals_ok && g.last_played ? ui::time_text(g.last_played) : "—");
    // Its age rating by the console's organisation (the last game check), and
    // whether the level in force blocks it.
    std::string rated;
    if (const GameFacts* facts = rating_flow::facts_of(g.app_id)) {
        PctlStatus st = {};
        pctl_status_fetch(&st);
        rated = rating_flow::game_rating(st, *facts);
        const int age = st.safety_level_ok ? rating_flow::level_age(st, st.safety_level) : -1;
        if (!rated.empty() && age > 0 && rating_logic::blocked(*facts, st.rating_org, (uint8_t)age))
            rated = aurore::getStr("playguard/activity/rating_blocked", rated);
    }
    rating->setDetailText(rated);
    ui::set_visible(rating.getView(), !rated.empty());

    // All time per user account: up to eight statistics and profile reads,
    // off the UI thread (the screen is up meanwhile, the note says so).
    accounts_note->setText("playguard/activity/loading"_i18n);
    if (!g.totals_ok) {
        this->show_accounts({}, 0);
        return;
    }
    std::weak_ptr<bool> weak = this->alive;
    const u64 app_id = g.app_id;
    ui::in_background("account play", [this, weak, app_id]() {
        auto found = std::make_shared<std::vector<AccountPlay>>(PLAYSTATS_MAX_ACCOUNTS);
        Result rc = 0;
        found->resize(playstats_by_account(app_id, found->data(), found->size(), &rc));
        if (ui::quitting()) return;
        aurore::sync(ui::guarded(weak, [this, found, rc]() { this->show_accounts(*found, rc); }));
    });
}

// The last twelve months the archive holds for the game, newest first (this
// month's with today's play: the archive never holds today).
void GameActivity::show_months()
{
    constexpr size_t SHOWN = 12;
    std::vector<activity_history::MonthTotal> list =
        this->history ? this->history->months(this->game.app_id, this->game.name) : std::vector<activity_history::MonthTotal>();
    if (this->history && this->stats && this->stats->windows_ok && this->game.today_s) {
        const auto& t = this->history->today;
        bool found = false;
        for (auto& m : list)
            if (m.year == t.year && m.month == t.month) {
                m.seconds += this->game.today_s;
                found = true;
            }
        if (!found) list.push_back({ t.year, t.month, this->game.today_s });
    }
    for (size_t i = 0; i < list.size() && i < SHOWN; i++) {
        const auto& m = list[list.size() - 1 - i];
        auto* cell = new aurore::DetailCell();
        cell->setFocusable(false);
        cell->setText(aurore::getStr(std::format("cadran/months/{}", m.month)) + " " + std::to_string(m.year));
        cell->setDetailText(ui::fmt_duration(m.seconds));
        months->addView(cell);
    }
    ui::set_visible_all({ { months_header.getView(), !list.empty() }, { months.getView(), !list.empty() } });
}

void GameActivity::show_accounts(const std::vector<AccountPlay>& by_account, Result rc)
{
    const GameStat& g = this->game;
    for (const AccountPlay& a : by_account) {
        auto* cell = new aurore::DetailCell();
        cell->setFocusable(false);
        cell->setText(a.nickname[0] ? std::string(a.nickname) : "?");
        cell->setDetailText(aurore::getStr("playguard/activity/account_value", ui::fmt_duration(a.total_s), (int)a.launches));
        accounts->addView(cell);
    }
    // The game's own total less the accounts': time with no account chosen
    // (some games never ask) or on an account deleted since. Only against
    // every account's total (one account's is already its own), and the
    // accounts read.
    const bool comparable = this->every_account && g.totals_ok && R_SUCCEEDED(rc);
    const uint64_t nobody = comparable ? activity_summary::unattributed_s(g.total_s, by_account.data(), by_account.size()) : 0;
    if (nobody) {
        auto* cell = new aurore::DetailCell();
        cell->setFocusable(false);
        cell->setText("playguard/activity/account_nobody"_i18n);
        cell->setDetailText(ui::fmt_duration(nobody));
        accounts->addView(cell);
    }
    std::string note;
    if (!g.totals_ok) note = "playguard/activity/accounts_none"_i18n;
    else if (by_account.empty() && R_FAILED(rc)) note = "playguard/activity/err_stats"_i18n + " — " + ui::rc_text(rc);
    else if (by_account.empty()) note = "playguard/activity/accounts_none"_i18n;
    accounts_note->setText(note);
    ui::set_visible(accounts_note.getView(), !note.empty());
}
