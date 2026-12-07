// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/tab_base.hpp"

#include <yoga/Yoga.h>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/motion.hpp>
#include <aurore/cadran/view/tab_badge.hpp>

#include "action/notices.hpp"
#include "action/frame_stats_flow.hpp"
#include "action/play_data.hpp"
#include "app.hpp"
#include "core/sim_env.h"
#include "ui/play_ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

// The tab last shown (tabs are deleted when another one is opened).
static TabBase* s_shown = nullptr;
static std::string s_main_screen;   // main_screen()

TabBase::TabBase(const std::string& xml_res, bool refreshes)
{
    this->inflateFromXMLRes(xml_res);
    // "xml/tab/overview.xml" -> "tab/overview"
    this->screen = xml_res.substr(xml_res.rfind("xml/") == 0 ? 4 : 0);
    if (this->screen.size() > 4 && this->screen.ends_with(".xml"))
        this->screen.resize(this->screen.size() - 4);
    if (refreshes)
        this->registerAction("playguard/hints/refresh"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
            this->refresh();
            return true;
        });
    if (auto* note = dynamic_cast<aurore::Label*>(this->getView("tab_ro_note"))) note->setSingleLine(false);
    klog::debug("tab", "{}: built ({})", this->screen, refreshes ? "X refreshes it" : "no X refresh");
}

TabBase::~TabBase()
{
    klog::debug("tab", "{}: freed{}", this->screen, s_shown == this ? " (was the one shown)" : "");
    if (s_shown == this) s_shown = nullptr;
    if (this->notice_listener) notices::unlisten(this->notice_listener);
}

void TabBase::mark(aurore::Box* row, std::vector<std::string> ids)
{
    TabBadge* badge = TabBadge::on_row(row);
    if (!badge) return;
    // Before the badge, in its colour.
    auto* reason = cadran::kit::label("", cadran::kit::TEXT_BODY, "cadran/amber");
    reason->setSingleLine(true);
    // Placed as its row places it: centred on a row's height, under the
    // title of a tile (a column), where its value starts (update_marks()).
    reason->setHorizontalAlign(aurore::HorizontalAlign::LEFT);
    reason->setVisibility(aurore::Visibility::GONE);
    row->addView(reason, row->getChildren().size() - 1);
    klog::verbose("tab", "{}: row marked for the bell ({} ids, {} marked rows)", this->screen, ids.size(), this->marks.size() + 1);
    this->marks.push_back({ row, badge, reason, std::move(ids) });
    if (!this->notice_listener) this->notice_listener = notices::listen([this]() { this->update_marks(); });
    this->update_marks();
}

void TabBase::update_marks()
{
    for (const auto& m : this->marks) {
        const int count = notices::count_of(m.ids);
        m.badge->set_count(count);
        klog::verbose("tab", "{}: bell badge {} ({} ids)", this->screen, count, m.ids.size());
        // A row whose value is only its "›": the badge says the way in, and
        // what it is for takes the value's place.
        std::string reason;
        if (auto* cell = dynamic_cast<aurore::DetailCell*>(m.row))
            if (cadran::kit::without_chevron(cell->detail->getFullText()).empty()) {
                cell->detail->setVisibility(count > 0 ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
                if (count > 0) reason = notices::reason_of(m.ids);
            }
        // On a tile (a column), where its value starts, under its title (its
        // line fitted by the tile: cadran::List::tiles()).
        if (auto* cell = dynamic_cast<aurore::DetailCell*>(m.row); cell && m.row->getAxis() == aurore::Axis::COLUMN) {
            const YGValue indent = YGNodeStyleGetMargin(cell->detail->getYGNode(), YGEdgeLeft);
            m.reason->setMarginLeft(indent.unit == YGUnitPoint ? indent.value : 0.0f);
        }
        ui::set_text(m.reason, reason);
        ui::set_visible(m.reason, !reason.empty());
    }
}

aurore::View* TabBase::getDefaultFocus()
{
    // Only the first time: back from the sidebar later, the row left.
    if (!this->focused_once)
        for (const auto& m : this->marks)
            if (m.row->getVisibility() == aurore::Visibility::VISIBLE && notices::count_of(m.ids) > 0) return m.row;
    return aurore::Box::getDefaultFocus();
}

void TabBase::onChildFocusGained(aurore::View* directChild, aurore::View* focusedView)
{
    aurore::Box::onChildFocusGained(directChild, focusedView);
    this->focused_once = true;
}

void TabBase::update_ro_note()
{
    if (auto* note = dynamic_cast<aurore::Label*>(this->getView("tab_ro_note"))) ui::set_visible(note, app::read_only());
}

void TabBase::willAppear(bool resetState)
{
    aurore::Box::willAppear(resetState);
    klog::debug("tab", "{}: shown (reset {}, {} on screen before, read-only {})", this->screen, resetState, s_shown ? s_shown->screen : std::string("none"),
                app::read_only());
    s_shown = this;
    for (aurore::View* v = this; v; v = v->hasParent() ? v->getParent() : nullptr)
        if (v->getId() == "main_tabs") s_main_screen = this->screen;
    frame_stats_flow::set_screen(this->screen);
    this->update_ro_note();
    // A row made a tile after mark() (cadran::List::tiles): its words laid
    // out for it.
    this->update_marks();
    this->refresh();
    // Opened (not back from a dialog or a screen over it): the tab rises
    // into place, its lines in cascade after it (cadran::List::apply).
    if (!this->revealed) {
        klog::verbose("tab", "{}: first reveal", this->screen);
        this->revealed = true;
        motion::reveal(this, 6.0f, 160);
    }
    // The smoke test's "alarm" (PLAYGUARD_SIM_TAB_RACE): a read of the play
    // data ending as a tab replaces another, the one replaced not freed yet.
    // Only the new tab may answer (the header's pill, #251).
    if (sim_env_flag("PLAYGUARD_SIM_TAB_RACE")) play_data::notify();
}

bool TabBase::shown() const
{
    return s_shown == this;
}

std::string TabBase::shown_screen()
{
    return s_shown ? s_shown->screen : "";
}

std::string TabBase::main_screen()
{
    return s_main_screen;
}

void TabBase::refresh_shown()
{
    if (!s_shown) {
        klog::verbose("tab", "refresh_shown: no tab on screen");
        return;
    }
    klog::verbose("tab", "{}: refreshed from outside (data or bell changed)", s_shown->screen);
    s_shown->update_ro_note();
    s_shown->refresh();
}

void TabBase::enable_auto_refresh(int period_ms)
{
    klog::debug("tab", "{}: auto refresh every {} ms", this->screen, period_ms);
    this->auto_timer.setPeriod(period_ms);
    this->auto_timer.setCallback([this]() {
        if (!app::in_focus()) return;
        if (!this->shown()) return;   // replaced, waiting to be freed
        if (!ui::on_top(this->getParentActivity())) {
            klog::verbose("tab", "{}: auto refresh skipped (a screen is over it)", this->screen);
            return;
        }
        klog::verbose("tab", "{}: auto refresh", this->screen);
        this->refresh();
    });
    this->auto_timer.start();
}
