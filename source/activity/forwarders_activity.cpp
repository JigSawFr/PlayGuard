// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/forwarders_activity.hpp"

#include <algorithm>
#include <utility>
#include <set>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_list.hpp>
#include <aurore/cadran/ui/cadran_text.hpp>
#include <aurore/cadran/util/text.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "action/forwarder_flow.hpp"
#include "action/forwarders_text.hpp"
#include "action/game_icons.hpp"
#include "action/hbmenu_lock.hpp"
#include "activity/forwarders_pickers.hpp"
#include "activity/icon_sheet.hpp"
#include "app.hpp"
#include "kit_text.hpp"
#include "ui/play_text.hpp"
#include "ui/play_ui.hpp"
#include "util/forwarders.hpp"
#include "util/nro.hpp"
#include "util/paths.hpp"
#include "util/perf.hpp"
#include "view/game_cell.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;
using forwarders_logic::Row;
using forwarders_logic::State;

namespace
{

using forwarders_text::state_only;

// When its pause ends, for the texts below ("" when not paused).
std::string until(const Row& r)
{
    return r.paused_until ? forwarder_flow::until_label(r.paused_until) : "";
}

std::string state_text(const Row& r, bool full = false)
{
    return forwarders_text::state_text(r, until(r), full);
}

std::string list_text(const Row& r)
{
    return forwarders_text::list_text(r, until(r));
}

std::vector<GameCell::Mark> list_marks(const Row& r)
{
    std::vector<GameCell::Mark> out;
    for (const forwarders_text::Mark& m : forwarders_text::list_marks(r)) out.push_back({ m.icon, m.color_key });
    return out;
}

// A box of the grouped list: the focus coming from below goes to its last
// line, from above to its first (Aurore's own: the line focused last),
// so the arrows walk the lines in order across the groups.
template <class Base>
class Nearest : public Base
{
  public:
    using Base::Base;
    aurore::View* getDefaultFocus() override
    {
        if (this->getVisibility() != aurore::Visibility::VISIBLE) return nullptr;
        aurore::View* now = aurore::Application::getCurrentFocus();
        const std::vector<aurore::View*>& kids = this->getChildren();
        const bool below = now && !kids.empty() && now->getY() >= this->getY() + this->getHeight();
        if (!below) {
            for (aurore::View* kid : kids)
                if (aurore::View* v = kid->getDefaultFocus()) return v;
            return nullptr;
        }
        for (size_t i = kids.size(); i-- > 0;)
            if (aurore::View* v = kids[i]->getDefaultFocus()) return v;
        return nullptr;
    }
};

// Under the protected ones: what each icon at their lines' end says, those
// shown only (`used`: their icons' names).
aurore::Box* legend(const std::vector<std::string>& used)
{
    static const std::pair<const char*, const char*> MARKS[] = {
        { "key", "playguard/forwarders/state_pin" },          { "unlock", "playguard/forwarders/action_hours" },
        { "stop", "playguard/forwarders/action_closed" },     { "timer", "playguard/forwarders/action_limit" },
        { "pause", "playguard/forwarders/detail_paused" },
    };
    auto* box = new aurore::Box(aurore::Axis::ROW);
    box->setWrap(aurore::Wrap::WRAP);   // on two lines when the words are long
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setMargins(8, 8, 0, 10);
    for (const auto& [icon, key] : MARKS) {
        if (!std::ranges::contains(used, icon)) continue;
        auto* item = new aurore::Box(aurore::Axis::ROW);
        item->setAlignItems(aurore::AlignItems::CENTER);
        item->setMarginRight(22);
        item->setMarginBottom(4);
        CadranIcon* glyph = cadran::kit::icon(icon, 16, std::string(icon) == "pause" ? "cadran/amber" : "cadran/teal");
        glyph->setMarginRight(6);
        item->addView(glyph);
        aurore::Label* word = cadran::kit::label(aurore::getStr(key), cadran::kit::TEXT_META, "cadran/text3");
        word->setSingleLine(true);
        item->addView(word);
        box->addView(item);
    }
    return box;
}

}   // namespace

void ForwardersActivity::onContentAvailable()
{
    klog::debug("forwarders", "ForwardersActivity: opened");
    note->setSingleLine(false);
    warning->setSingleLine(false);
    cadran::kit::empty_around(empty, "home");
    game_note->setSingleLine(false);
    self_cell->registerClickAction([this](aurore::View*) {
        klog::debug("forwarders", "tap: self_cell");
        if (const Row* own = forwarders_logic::self_row(this->list_rows)) {
            if (own->state != State::NotInstalled) {
                this->actions(*own);
                return true;
            }
        }
        if (ui::refuse_read_only()) return true;
        forwarder_flow::create_self(this->then_rebuild());
        return true;
    });
    other->setDetailText(ui::opens());
    other->registerClickAction([this](aurore::View*) {
        klog::debug("forwarders", "tap: other");
        if (ui::refuse_read_only()) return true;
        this->pick_homebrew();
        return true;
    });
    ui::show_writable(other, !app::read_only());
    lock_note->setSingleLine(false);
    lock_cell->registerClickAction([this](aurore::View*) {
        klog::debug("forwarders", "tap: lock_cell");
        std::weak_ptr<bool> weak = this->alive;
        // The setup may make forwarders: the list again, the focus kept here.
        const auto after = [this, weak](bool) {
            aurore::sync([this, weak]() {
                if (!weak.expired()) this->rebuild(0, lock_cell.getView());
            });
        };
        if (hbmenu_lock::locked()) hbmenu_lock::unlock(after);
        else hbmenu_lock::lock(after);
        return true;
    });
    reinstall->setDetailText(ui::opens());
    reinstall->registerClickAction([this](aurore::View*) {
        klog::debug("forwarders", "tap: reinstall");
        if (ui::refuse_read_only()) return true;
        forwarder_flow::reinstall_all(this->then_rebuild());
        return true;
    });
    protect_all->registerClickAction([this](aurore::View*) {
        klog::debug("forwarders", "tap: protect_all");
        if (ui::refuse_read_only()) return true;
        forwarder_flow::protect_all(this->then_rebuild());
        return true;
    });
    pause_cell->registerClickAction([this](aurore::View*) {
        klog::debug("forwarders", "tap: pause_cell");
        if (ui::refuse_read_only()) return true;
        this->pick_pause();
        return true;
    });
    ui::show_writable(pause_cell, !app::read_only());
    wait_cell->registerClickAction([this](aurore::View*) {
        klog::debug("forwarders", "tap: wait_cell");
        if (ui::refuse_read_only()) return true;
        this->pick_wait();
        return true;
    });
    ui::show_writable(wait_cell, !app::read_only());
    week_cell->setDetailText(ui::opens());
    week_cell->registerClickAction([](aurore::View*) {
        klog::debug("forwarders", "tap: week_cell");
        forwarder_flow::show_week();
        return true;
    });
    lock_check->setDetailText(ui::opens());
    lock_check->registerClickAction([this](aurore::View*) {
        klog::debug("forwarders", "tap: lock_check");
        hbmenu_lock::show_check(this->then_rebuild());
        return true;
    });
    ui::show_writable(reinstall, !app::read_only());
    ui::show_writable(protect_all, !app::read_only());
    cadran::List(this->getContentView(), true)
        .apply({ { "fw_self", "home" }, { "fw_other", "plus" }, { "fw_reinstall", "refresh" }, { "fw_lock", "lock" },
                 { "fw_protect_all", "shield" }, { "fw_pause", "timer" }, { "fw_wait", "bolt" }, { "fw_week", "calendar" }, { "fw_lock_check", "eye" } });
    // Without the forwarders' program (a build from elsewhere), nothing can
    // be added: said instead of the two lines.
    if (!forwarder_flow::loader_present()) {
        warning->setText("playguard/forwarders/no_loader"_i18n);
        ui::set_visible(warning.getView(), true);
        ui::set_visible(self_cell.getView(), false);
        ui::set_visible(other.getView(), false);
        ui::set_visible(lock_header.getView(), false);
        ui::set_visible(lock_cell.getView(), false);
        ui::set_visible(lock_note.getView(), false);
        ui::set_visible(reinstall.getView(), false);
        ui::set_visible(protect_all.getView(), false);
        ui::set_visible(lock_check.getView(), false);
        ui::set_visible(pause_cell.getView(), false);
        ui::set_visible(wait_cell.getView(), false);
        ui::set_visible(week_cell.getView(), false);
    } else {
        this->show_patches();
    }
    // Y: what this screen does, in the guide (a QR code).
    this->getContentView()->registerAction("playguard/forwarders/help"_i18n, aurore::BUTTON_Y, [](aurore::View*) {
        ui::qr_dialog("playguard/forwarders/help_body"_i18n, app::doc_url("features", "forwarders"));
        return true;
    });
    // The first list at once: the screen is not on top yet while it opens.
    this->build();
}

void ForwardersActivity::fixes()
{
    // What the card says is missing or open, each a press away; then the check.
    const hbmenu_lock::Summary s = hbmenu_lock::summary();
    const forwarders_logic::LockCheck& c = s.check;
    using Tone = ui::Choice::Tone;
    static const char* const STEP_ICONS[] = { "key", "chip", "home", "lock", "check" };   // SetupStep::Kind's order
    std::vector<ui::Choice> choices;
    const bool writable = !app::read_only();
    if (writable && !s.locked)
        for (const hbmenu_lock::SetupStep& step : hbmenu_lock::setup_steps(c))
            if (!step.done) {
                const hbmenu_lock::SetupStep::Kind kind = step.kind;
                choices.push_back({ step.label, [this, kind]() { hbmenu_lock::run_step(kind, this->then_rebuild()); },
                                    STEP_ICONS[kind], "", "", Tone::WARN });
            }
    for (const Row& r : this->list_rows) {
        if (!writable || r.state == State::NotInstalled || r.self) continue;
        const Row copy = r;
        if (r.state == State::Elsewhere)
            choices.push_back({ aurore::getStr("playguard/forwarders/fix_delete", r.name),
                                [this, copy]() { this->remove_with_undo(copy); }, "trash", "", "", Tone::DANGER });
        else if (!r.pin && (forwarders_logic::is_menu(r.nro) || !s.locked))
            choices.push_back({ aurore::getStr("playguard/forwarders/fix_protect", r.name),
                                [this, copy]() { forwarder_flow::set_pin(copy, true, this->then_rebuild(copy.id)); }, "key" });
    }
    // Built with an older loader: made again, in one go.
    if (writable && !forwarder_flow::to_refresh().empty())
        choices.push_back({ "playguard/forwarders/refresh"_i18n, [this]() { forwarder_flow::refresh(this->then_rebuild()); },
                            "refresh" });
    // Made before they carried their rules: made again, in one go.
    if (writable && !forwarder_flow::to_remake().empty())
        choices.push_back({ "playguard/forwarders/fix_remake"_i18n, [this]() { forwarder_flow::remake(this->then_rebuild()); },
                            "refresh" });
    if (writable && !s.locked && c.ready())
        choices.push_back({ "playguard/hbmenu/cell"_i18n, [this]() { hbmenu_lock::lock(this->then_rebuild()); }, "lock", "", "",
                            Tone::ON });
    choices.push_back({ "playguard/hbmenu/check"_i18n, [this]() { hbmenu_lock::show_check(this->then_rebuild()); }, "list" });
    choices.push_back({ "playguard/hbmenu/rescue"_i18n, []() { hbmenu_lock::show_rescue(); }, "file" });
    ui::pick_actions("playguard/hbmenu/section"_i18n, choices);
}

void ForwardersActivity::offer_undo(std::function<void()> undo)
{
    // ZR, for a few seconds, as the change history's own undo.
    constexpr long OFFER_MS = 8000;
    this->withdraw_undo();
    aurore::View* view = this->getContentView();
    std::weak_ptr<bool> weak = this->alive;
    this->undo_action = view->registerAction("playguard/history/undo_hint"_i18n, aurore::BUTTON_RT, [this, weak, undo](aurore::View*) {
        if (weak.expired()) return true;
        this->withdraw_undo();
        undo();
        return true;
    });
    aurore::Application::getGlobalHintsUpdateEvent()->fire();
    this->undo_timer = aurore::delay(OFFER_MS, [this, weak]() {
        if (!weak.expired()) this->withdraw_undo();
    });
}

void ForwardersActivity::withdraw_undo()
{
    if (!this->undo_action) return;
    aurore::cancelDelay(this->undo_timer);
    this->getContentView()->unregisterAction(this->undo_action);
    this->undo_action = 0;
    aurore::Application::getGlobalHintsUpdateEvent()->fire();
}

void ForwardersActivity::remove_with_undo(const Row& row)
{
    forwarders::Made m;
    const bool known = forwarders::find(row.id, &m);
    std::weak_ptr<bool> weak = this->alive;
    forwarder_flow::remove(row, [this, weak, known, m](bool ok) {
        aurore::sync([this, weak, known, m, ok]() {
            if (weak.expired()) return;
            this->rebuild();
            // Made here: installed again from its .nro (the same program ID).
            if (ok && known)
                this->offer_undo([this, m]() { forwarder_flow::put_back(m, true, this->then_rebuild(m.id)); });
        });
    });
}

void ForwardersActivity::show_lock()
{
    using ui::Check;
    const hbmenu_lock::Summary s = hbmenu_lock::summary();
    const bool on = s.locked;
    lock_cell->setDetailText(on ? "playguard/hbmenu/state_locked"_i18n : "playguard/hbmenu/state_open"_i18n);
    ui::show_writable(lock_cell, !app::read_only(), "cadran/text", on ? "cadran/teal" : "cadran/text2");
    const GatePauseRule rule = forwarder_flow::pause_rule();
    pause_cell->setDetailText(forwarder_flow::pause_label(rule.tries, rule.minutes));
    wait_cell->setDetailText(forwarder_flow::wait_label(forwarder_flow::launch_wait()));
    if (!forwarder_flow::loader_present()) {
        ui::set_visible(summary.getView(), false);
        return;
    }
    // The ways back: PlayGuard's own, the menus seen working, those not started yet.
    const forwarders_logic::LockCheck& c = s.check;
    std::string routes;
    const auto add = [&routes](const std::string& n) { routes += (routes.empty() ? "" : ", ") + n; };
    if (c.self) add("PlayGuard");
    for (const std::string& m : c.menus) {
        const bool seen = std::ranges::contains(c.verified, m);
        add(seen ? m : aurore::getStr("playguard/hbmenu/summary_untried", m));
    }
    const bool both = c.self && !c.verified.empty();
    std::vector<ui::CheckLine> lines = {
        { on ? Check::Ok : Check::Info, on ? "playguard/hbmenu/summary_locked"_i18n : "playguard/hbmenu/summary_open"_i18n },
        { both ? Check::Ok : on ? Check::Bad : Check::Warn,
          aurore::getStr("playguard/hbmenu/summary_routes", routes.empty() ? "playguard/hbmenu/check_none"_i18n : routes) },
    };
    if (c.open_doors.empty()) lines.push_back({ Check::Ok, "playguard/hbmenu/line_no_doors"_i18n });
    else {
        std::string doors;
        for (const std::string& d : c.open_doors) doors += (doors.empty() ? "" : ", ") + d;
        lines.push_back({ Check::Warn, aurore::getStr("playguard/hbmenu/summary_doors", doors) });
    }
    lines.push_back({ Check::Info, s.module ? "playguard/hbmenu/summary_module"_i18n : "playguard/hbmenu/summary_no_module"_i18n });
    ui::batch_layout(summary.getView(), [this, &lines, on]() {
        summary->clearViews();
        // A on it: what to do about what it says (fixes).
        aurore::Box* card = cadran::kit::card(true, false);
        card->setCornerRadius(22);
        card->setHighlightCornerRadius(22);
        card->setPadding(22, 26, 22, 26);
        card->registerClickAction([this](aurore::View*) {
            klog::debug("forwarders", "tap: card");
            this->fixes();
            return true;
        });
        card->addGestureRecognizer(new aurore::TapGestureRecognizer(card));
        auto* head = new aurore::Box(aurore::Axis::ROW);
        head->setAlignItems(aurore::AlignItems::CENTER);
        aurore::Box* kick = cadran::kit::kicker(on ? "lock" : "unlock", "playguard/hbmenu/section"_i18n);
        kick->setGrow(1.0f);
        head->addView(kick);
        aurore::Box* a = cadran::kit::key("A", 20);
        a->setMarginRight(6);
        head->addView(a);
        head->addView(cadran::kit::label("playguard/hbmenu/card_fix"_i18n, 15, "cadran/text2"));
        card->addView(head);
        for (const ui::CheckLine& l : lines) {
            aurore::Box* row = ui::check_row(l);
            row->setMarginTop(10);
            card->addView(row);
        }
        summary->addView(card);
    });
    ui::set_visible(summary.getView(), true);
}

void ForwardersActivity::show_patches()
{
    const std::string problem = forwarder_flow::patches_problem();
    if (!problem.empty()) warning->setText(problem);
    ui::set_visible(warning.getView(), !problem.empty());
}

void ForwardersActivity::show_self()
{
    const Row* own = forwarders_logic::self_row(this->list_rows);
    const bool on = own && own->state != State::NotInstalled;
    self_cell->setDetailText(on ? state_text(*own) : "playguard/forwarders/add"_i18n);
    // Read-only: greyed when it would add it (its details stay a press away).
    ui::show_writable(self_cell, on || !app::read_only(), "cadran/text",
                      on && own->state == State::Ready ? "cadran/teal" : "cadran/text2");
}

std::function<void(bool)> ForwardersActivity::then_rebuild(uint64_t id)
{
    std::weak_ptr<bool> weak = this->alive;
    return [this, weak, id](bool) {
        // Next frame: the dialog that ran this gives the focus back first,
        // to a cell the rebuild then moves it away from before deleting it.
        aurore::sync([this, weak, id]() {
            if (!weak.expired()) this->rebuild(id);
        });
    };
}

void ForwardersActivity::rebuild(uint64_t focus_id, aurore::View* keep)
{
    // Under a dialog (one a change opened after it, the rescue sheet): once
    // it is closed, so the focus is not taken from it.
    if (!ui::on_top(this)) {
        std::weak_ptr<bool> weak = this->alive;
        aurore::delay(150, [this, weak, focus_id, keep]() {
            if (!weak.expired()) this->rebuild(focus_id, keep);
        });
        return;
    }
    this->build(focus_id, keep);
}

void ForwardersActivity::build(uint64_t focus_id, aurore::View* keep)
{
    perf::Timed timed("Forwarders list");   // the diagnostic report's timings
    // The focus to a cell that stays before the old rows go.
    aurore::Application::giveFocus(keep ? keep : (aurore::View*)self_cell.getView());
    this->cells.clear();
    this->list_rows = forwarder_flow::rows();
    // By group: PlayGuard's own, the others made here (protected or not:
    // their icon's badge says it), another app's, no longer on the HOME
    // menu; by name in each (forwarders_logic::merge).
    const auto group_of = [](const Row& r) {
        if (r.state == State::NotInstalled) return 3;
        if (r.state == State::Elsewhere) return 2;
        return r.self ? 0 : 1;
    };
    static const char* const LABELS[] = { nullptr, nullptr, "playguard/forwarders/group_elsewhere",
                                          "playguard/forwarders/group_gone" };
    int groups = 0;
    for (int g = 0; g < 4; g++)
        for (const Row& r : this->list_rows)
            if (group_of(r) == g) {
                groups++;
                break;
            }
    aurore::View* focus = nullptr;
    aurore::View* first = nullptr;
    ui::batch_layout(list.getView(), [&]() {
        list->clearViews();
        auto* groups_box = new Nearest<aurore::Box>(aurore::Axis::COLUMN);
        groups_box->setAlignItems(aurore::AlignItems::STRETCH);
        list->addView(groups_box);
        for (int g = 0; g < 4; g++) {
            cadran::Card* card = nullptr;
            for (const Row& r : this->list_rows) {
                if (group_of(r) != g) continue;
                if (!card) {
                    // Named when there is more than one group.
                    if (groups > 1 && LABELS[g]) {
                        aurore::Label* label = cadran::kit::label(aurore::getStr(LABELS[g]), 15, "cadran/text3");
                        label->setMarginTop(groups_box->getChildren().empty() ? 0 : 12);
                        label->setMarginBottom(6);
                        label->setMarginLeft(8);
                        groups_box->addView(label);
                    }
                    card = new Nearest<cadran::Card>();
                    if (!groups_box->getChildren().empty()) card->setMarginTop(groups > 1 && LABELS[g] ? 0 : 10);
                    groups_box->addView(card);
                }
                auto* cell = new GameCell(game_icons::wanted());
                cell->setText(r.name);
                cell->setDetailText(list_text(r));
                cell->set_marks(list_marks(r));
                cell->detail->setThemeColor("textColor", r.paused_until || (r.pin && !r.carried) ? "cadran/amber"
                                                         : r.state == State::Ready     ? "cadran/teal"
                                                         : r.state == State::Elsewhere ? "cadran/text2"
                                                                                       : "cadran/amber");
                // On its icon: protected (a lock; a check for a menu seen
                // working), or made here and starting without the PIN.
                if (r.pin) cell->set_badge(r.verified && forwarders_logic::is_menu(r.nro) ? "check" : "lock");
                else if (!r.self && r.state != State::Elsewhere && r.state != State::NotInstalled)
                    cell->set_badge("unlock", "cadran/amber");
                const Row copy = r;
                cell->registerClickAction([this, copy](aurore::View*) {
                    klog::debug("forwarders", "tap: cell");
                    this->actions(copy);
                    return true;
                });
                card->addView(cell);
                cadran::List::row(cell);
                if (r.state != State::NotInstalled) this->cells.push_back({ r.id, cell });
                if (r.id == focus_id) focus = cell;
                if (!first) first = cell;
            }
            if (g == 1 && card) {
                std::vector<std::string> used;
                for (const Row& r : this->list_rows)
                    if (group_of(r) == 1)
                        for (const GameCell::Mark& m : list_marks(r)) used.push_back(m.icon);
                groups_box->addView(legend(used));
            }
        }
    });
    ui::set_visible(list.getView(), !this->list_rows.empty());
    ui::set_visible(empty.getView(), this->list_rows.empty());
    this->show_self();
    this->show_lock();
    this->load_icons();
    // The view kept, else the forwarder asked for, else the first one, else PlayGuard's line.
    if (keep) focus = keep;
    if (!focus && first && !focus_id) focus = first;
    aurore::Application::giveFocus(focus ? focus : (aurore::View*)self_cell.getView());
}

void ForwardersActivity::load_icons()
{
    if (!game_icons::wanted()) return;
    std::vector<u64> ids;
    for (const auto& c : this->cells) {
        bool owned = false;
        c.second->set_icon_game(c.first);
        if (const int tex = game_icons::texture(c.first, owned)) c.second->set_icon_texture(tex, owned);
        else if (!game_icons::known(c.first)) ids.push_back(c.first);
    }
    if (ids.empty()) return;
    std::weak_ptr<bool> weak = this->alive;
    game_icons::load(ids, [this, weak]() {
        if (weak.expired()) return;
        for (const auto& c : this->cells) {
            bool owned = false;
            if (const int tex = game_icons::texture(c.first, owned)) c.second->set_icon_texture(tex, owned);
        }
    });
}

void ForwardersActivity::actions(const Row& row)
{
    const Row r = row;
    // Read-only: its details only (every other line changes the console).
    if (app::read_only()) {
        this->details(r);
        return;
    }
    using Tone = ui::Choice::Tone;
    // By group: the forwarder itself, its protection, installing and deleting.
    const std::string own = "playguard/forwarders/sheet_forwarder"_i18n;
    const std::string guard = "playguard/forwarders/sheet_protection"_i18n;
    const std::string files = "playguard/forwarders/sheet_install"_i18n;
    std::vector<ui::Choice> choices;
    choices.push_back({ "playguard/forwarders/action_details"_i18n, [this, r]() { this->details(r); }, "info", "", own });
    const auto rebuild = [this, r]() { forwarder_flow::rebuild(r, "", "", this->then_rebuild(r.id)); };
    if (r.state == State::Ready || r.state == State::NroMissing || r.state == State::GateMissing) {
        choices.push_back({ "playguard/forwarders/action_rename"_i18n, [this, r]() { this->rename(r); }, "pencil", "", own });
        choices.push_back({ "playguard/forwarders/action_author"_i18n, [this, r]() { this->change_author(r); }, "user", "", own });
        choices.push_back({ "playguard/forwarders/action_version"_i18n, [this, r]() { this->change_version(r); }, "tag",
                            r.version, own });
        choices.push_back({ "playguard/forwarders/action_own_texts"_i18n,
                            [this, r]() { forwarder_flow::use_own_texts(r, this->then_rebuild(r.id)); }, "restore", "", own });
        choices.push_back({ "playguard/forwarders/action_icon"_i18n, [this, r]() { this->pick_icon(r); }, "sparkle", "", own });
        // How the HOME menu starts it: each switch made again with the PIN.
        const auto option = [this, r](void (*flip)(forwarder_flow::Options&)) {
            return [this, r, flip]() {
                forwarder_flow::Options o = { r.ask_user, r.screenshots, r.video };
                flip(o);
                forwarder_flow::set_options(r, o, this->then_rebuild(r.id));
            };
        };
        const std::string launch = "playguard/forwarders/sheet_launch"_i18n;
        choices.push_back(ui::Choice("playguard/forwarders/action_ask_user"_i18n,
                                     option([](forwarder_flow::Options& o) { o.ask_user = !o.ask_user; }), "user", "", launch)
                              .switched(r.ask_user));
        choices.push_back(ui::Choice("playguard/forwarders/action_screenshots"_i18n,
                                     option([](forwarder_flow::Options& o) { o.screenshots = !o.screenshots; }), "eye", "", launch)
                              .switched(r.screenshots));
        choices.push_back(ui::Choice("playguard/forwarders/action_video"_i18n,
                                     option([](forwarder_flow::Options& o) { o.video = !o.video; }), "tv", "", launch)
                              .switched(r.video));
        if (!r.self)
            choices.push_back(ui::Choice("playguard/forwarders/action_pin"_i18n,
                                         [this, r]() { this->pin(r, !r.pin); }, "key",
                                         "", guard)
                                  .switched(r.pin));
        if (r.paused_until)
            choices.push_back({ "playguard/forwarders/action_lift"_i18n,
                                [this, r]() { forwarder_flow::lift_pause(r, this->then_rebuild(r.id)); }, "pause",
                                forwarder_flow::until_label(r.paused_until), guard, Tone::WARN });
        if (!r.self && r.pin) {
            // What is set now at each line's end.
            const forwarder_flow::Hours free = { r.free_days, r.free_from, r.free_to, r.free2_days, r.free2_from, r.free2_to };
            const std::string off = "playguard/common/off"_i18n;
            choices.push_back({ "playguard/forwarders/action_hours"_i18n, [this, r]() { this->pick_hours(r, false); }, "unlock",
                                r.free_days ? forwarder_flow::hours_label(free) : off, guard,
                                r.free_days ? Tone::ON : Tone::PLAIN });
            choices.push_back({ "playguard/forwarders/action_closed"_i18n, [this, r]() { this->pick_hours(r, true); }, "stop",
                                r.closed_days ? forwarder_flow::hours_label(r.closed_days, r.closed_from, r.closed_to) : off,
                                guard, r.closed_days ? Tone::ON : Tone::PLAIN });
            choices.push_back(ui::Choice("playguard/forwarders/action_limit"_i18n, [this, r]() { this->limit(r, !r.limit); },
                                         "timer", "", guard)
                                  .switched(r.limit));
        }
        choices.push_back({ "playguard/forwarders/action_rebuild"_i18n, rebuild, "refresh", "", files });
    }
    if (r.state == State::NotInstalled) {
        choices.push_back({ "playguard/forwarders/action_rebuild"_i18n, rebuild, "refresh", "", files });
        choices.push_back({ "playguard/forwarders/action_forget"_i18n,
                            [this, r]() {
                                forwarders::Made m;
                                const bool known = forwarders::find(r.id, &m);
                                std::weak_ptr<bool> weak = this->alive;
                                forwarder_flow::forget(r, [this, weak, known, m](bool ok) {
                                    aurore::sync([this, weak, known, m, ok]() {
                                        if (weak.expired()) return;
                                        this->rebuild();
                                        if (ok && known)
                                            this->offer_undo([this, m]() { forwarder_flow::put_back(m, false, this->then_rebuild(m.id)); });
                                    });
                                });
                            },
                            "trash", "", files, Tone::DANGER });
    } else {
        choices.push_back({ kit_text::str("common/delete"), [this, r]() { this->remove_with_undo(r); }, "trash", "", files,
                            Tone::DANGER });
    }
    ui::pick_actions(r.name, choices, state_text(r), this->icon_of(r.id));
}

int ForwardersActivity::icon_of(uint64_t id) const
{
    for (const auto& c : this->cells)
        if (c.first == id) return c.second->icon_texture();
    return 0;
}

void ForwardersActivity::details(const Row& r)
{
    using Tone = ui::Choice::Tone;
    const std::string unknown = "playguard/forwarders/unknown"_i18n;
    const std::string on = "playguard/common/on"_i18n, off = "playguard/common/off"_i18n;
    // Under its name: who made it, and its state.
    std::string made = r.state == State::Elsewhere ? "playguard/forwarders/state_elsewhere"_i18n
                                                   : "playguard/forwarders/made_here"_i18n;
    if (r.state != State::Elsewhere) made += " · " + state_only(r);
    if (r.pin && r.verified && forwarders_logic::is_menu(r.nro)) made += " · " + "playguard/forwarders/state_verified"_i18n;
    if (r.pin && !r.carried) made += " · " + "playguard/forwarders/state_remake"_i18n;
    // Its rules, one a line, each with the icon of its row in the list;
    // then what it is. A rule's line opens its editor, as the actions do (in
    // read-only mode, or for another app's, each line only closes the sheet).
    const bool edit = !app::read_only() && r.state != State::Elsewhere && r.state != State::NotInstalled;
    const auto open = [edit](std::function<void()> run) { return edit ? run : std::function<void()>(); };
    std::vector<ui::Choice> lines;
    const std::string guard = "playguard/forwarders/sheet_protection"_i18n;
    if (!r.self && r.state != State::Elsewhere) {
        lines.push_back({ "playguard/forwarders/state_pin"_i18n, open([this, r]() { this->pin(r, !r.pin); }), "key",
                          r.pin ? on : off, guard, r.pin ? Tone::ON : Tone::PLAIN });
        if (r.pin) {
            const forwarder_flow::Hours free = { r.free_days, r.free_from, r.free_to, r.free2_days, r.free2_from, r.free2_to };
            if (r.paused_until)
                lines.push_back({ "playguard/forwarders/detail_paused"_i18n,
                                  open([this, r]() { forwarder_flow::lift_pause(r, this->then_rebuild(r.id)); }), "pause",
                                  forwarder_flow::until_label(r.paused_until), guard, Tone::WARN });
            lines.push_back({ "playguard/forwarders/action_hours"_i18n, open([this, r]() { this->pick_hours(r, false); }),
                              "unlock", r.free_days ? forwarder_flow::hours_label(free) : off, guard,
                              r.free_days ? Tone::ON : Tone::PLAIN });
            lines.push_back({ "playguard/forwarders/action_closed"_i18n, open([this, r]() { this->pick_hours(r, true); }),
                              "stop",
                              r.closed_days ? forwarder_flow::hours_label(r.closed_days, r.closed_from, r.closed_to) : off,
                              guard, r.closed_days ? Tone::ON : Tone::PLAIN });
            lines.push_back({ "playguard/forwarders/action_limit"_i18n, open([this, r]() { this->limit(r, !r.limit); }),
                              "timer", r.limit ? on : off, guard, r.limit ? Tone::ON : Tone::PLAIN });
        }
    }
    const std::string facts = "playguard/forwarders/sheet_forwarder"_i18n;
    lines.push_back({ "playguard/forwarders/author"_i18n, open([this, r]() { this->change_author(r); }), "user",
                      r.author.empty() ? unknown : r.author, facts });
    if (r.state != State::Elsewhere) {
        const std::string launch = forwarder_flow::options_label({ r.ask_user, r.screenshots, r.video });
        lines.push_back({ "playguard/forwarders/sheet_launch"_i18n, nullptr, "user",
                          launch.empty() ? "playguard/forwarders/options_default"_i18n : launch, facts });
    }
    lines.push_back({ "playguard/tools/version"_i18n, nullptr, "tag", r.version.empty() ? unknown : r.version, facts });
    lines.push_back({ ".nro", nullptr, "file", r.nro.empty() ? unknown : nro::sd_path(r.nro), facts });
    lines.push_back({ "playguard/forwarders/program_id"_i18n, nullptr, "chip", forwarders::hex_id(r.id), facts });
    ui::pick_actions(r.name, lines, made, this->icon_of(r.id));
}

void ForwardersActivity::rename(const Row& row)
{
    const Row r = row;
    ui::prompt_text("playguard/forwarders/name"_i18n, r.name, (int)forwarders::MAX_NAME, [this, r](std::string typed) {
        const std::string name = forwarders::clean_text(typed, forwarders::MAX_NAME);
        if (name.empty() || name == r.name) return;
        forwarder_flow::rebuild(r, name, "", this->then_rebuild(r.id));
    });
}

void ForwardersActivity::change_author(const Row& row)
{
    const Row r = row;
    ui::prompt_text("playguard/forwarders/author"_i18n, r.author, (int)forwarders::MAX_AUTHOR, [this, r](std::string typed) {
        const std::string author = forwarders::clean_text(typed, forwarders::MAX_AUTHOR);
        if (author.empty() || author == r.author) return;
        forwarder_flow::rebuild(r, "", author, this->then_rebuild(r.id));
    });
}

void ForwardersActivity::change_version(const Row& row)
{
    const Row r = row;
    // Emptied: its .nro's own version again.
    ui::prompt_text("playguard/tools/version"_i18n, r.version, (int)forwarders::MAX_VERSION, [this, r](std::string typed) {
        const std::string version = forwarders::clean_version(typed);
        if (version == r.version) return;
        forwarder_flow::set_version(r, version, this->then_rebuild(r.id));
    });
}

void ForwardersActivity::hours(const Row& r, bool closed, const forwarder_flow::Hours& h)
{
    std::weak_ptr<bool> weak = this->alive;
    const auto after = [this, weak, r, closed](bool ok) {
        aurore::sync([this, weak, r, ok, closed]() {
            if (weak.expired()) return;
            this->rebuild(r.id);
            // The hours as they were, without the PIN again.
            if (ok)
                this->offer_undo([this, r, closed]() {
                    if (closed)
                        forwarder_flow::set_closed(r, r.closed_days, r.closed_from, r.closed_to, this->then_rebuild(r.id), false);
                    else
                        forwarder_flow::set_hours(r, { r.free_days, r.free_from, r.free_to, r.free2_days, r.free2_from, r.free2_to },
                                                  this->then_rebuild(r.id), false);
                });
        });
    };
    if (closed) forwarder_flow::set_closed(r, h.days, h.from, h.to, after);
    else forwarder_flow::set_hours(r, h, after);
}

void ForwardersActivity::limit(const Row& r, bool on)
{
    std::weak_ptr<bool> weak = this->alive;
    forwarder_flow::set_limit(r, on, [this, weak, r, on](bool ok) {
        aurore::sync([this, weak, r, ok, on]() {
            if (weak.expired()) return;
            this->rebuild(r.id);
            if (ok) this->offer_undo([this, r, on]() { forwarder_flow::set_limit(r, !on, this->then_rebuild(r.id), false); });
        });
    });
}

void ForwardersActivity::pin(const Row& r, bool on)
{
    std::weak_ptr<bool> weak = this->alive;
    forwarder_flow::set_pin(r, on, [this, weak, r, on](bool ok) {
        aurore::sync([this, weak, r, ok, on]() {
            if (weak.expired()) return;
            this->rebuild(r.id);
            // Put back as it was: asked for again (or no longer) the usual way.
            if (ok) this->offer_undo([this, r, on]() { forwarder_flow::set_pin(r, !on, this->then_rebuild(r.id)); });
        });
    });
}

void ForwardersActivity::pick_pause()
{
    forwarders_pickers::pause(this->alive, [this]() { this->show_lock(); });
}

void ForwardersActivity::pick_wait()
{
    forwarders_pickers::wait(this->alive, [this]() { this->show_lock(); });
}

void ForwardersActivity::pick_icon(const Row& row)
{
    const Row r = row;
    // Its .nro's own first, then PlayGuard's library, then the album's
    // screenshots, the newest first (none: the sheet says how to take one),
    // then the pictures dropped in the SD card's icons folder.
    std::vector<std::string> shots = forwarder_flow::album_shots();
    const forwarder_flow::IconFilesFound files = forwarder_flow::icon_files();
    std::weak_ptr<bool> weak = this->alive;
    icon_sheet::open(r, std::move(shots), files, [this, weak, r](const std::string& shot, int x) {
        if (weak.expired()) return;
        forwarder_flow::set_icon(r, shot, x, this->then_rebuild(r.id));
    });
}

void ForwardersActivity::pick_hours(const Row& row, bool closed)
{
    const Row r = row;
    forwarders_pickers::hours(r, closed, this->alive, [this, r, closed](const forwarder_flow::Hours& h) { this->hours(r, closed, h); });
}

void ForwardersActivity::pick_homebrew()
{
    const std::vector<std::string> found = forwarder_flow::homebrew();
    if (found.empty()) {
        ui::info("playguard/forwarders/pick_none"_i18n);
        return;
    }
    // The forwarders already made, to say so in the list.
    std::set<std::string> on_home;
    for (const forwarders_logic::Row& r : forwarder_flow::rows())
        if (!r.nro.empty()) on_home.insert(r.nro);
    struct Entry
    {
        std::string path, name, detail;
        std::vector<uint8_t> icon;   // the .nro's own icon (JPEG), empty when it has none
    };
    std::vector<Entry> entries;
    for (const std::string& p : found) {
        nro::Info info;
        nro::read((paths::sd_root() == "/" ? std::string() : paths::sd_root()) + p, info);
        const bool made = on_home.count(nro::sdmc_path(p)) > 0;
        entries.push_back({p, forwarders_logic::default_name(info.name, p),
                           forwarders_logic::pick_detail(info.author, info.version, p, made ? "playguard/forwarders/pick_on_home"_i18n : std::string()),
                           std::move(info.icon)});
    }
    std::stable_sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        return text::lower_ascii(a.name) < text::lower_ascii(b.name);
    });
    std::vector<std::string> names, details, paths;
    ui::PickOptions options;
    options.search = "playguard/forwarders/pick_search"_i18n;
    options.clear = "playguard/forwarders/pick_search_clear"_i18n;
    for (Entry& e : entries) {
        names.push_back(e.name);
        details.push_back(e.detail);
        paths.push_back(e.path);
        options.pictures.push_back(std::move(e.icon));
    }
    std::weak_ptr<bool> weak = this->alive;
    ui::pick("playguard/forwarders/pick_title"_i18n, names, 0, [this, weak, paths](int index) {
        if (weak.expired() || index < 0 || (size_t)index >= paths.size()) return;
        forwarder_flow::create(paths[(size_t)index], this->then_rebuild());
    }, false, details, {}, {}, options);
}
