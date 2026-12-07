// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/cadran_child_activity.hpp"

#include <format>
#include <string>
#include <utility>

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/motion.hpp>

#include "action/frame_stats_flow.hpp"
#include "action/pin_lock.hpp"
#include "action/pt_flow.hpp"
#include "action/pt_logic.hpp"
#include "activity/main_activity.hpp"
#include "ui/play_ui.hpp"
#include "util/date.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace
{
void keep_size(aurore::View* view)
{
    if (auto* label = dynamic_cast<aurore::Label*>(view)) label->setFontScaled(false);
    if (auto* box = dynamic_cast<aurore::Box*>(view))
        for (aurore::View* child : box->getChildren()) keep_size(child);
}

constexpr int LAST_MINUTES = 5;   // the end chip in amber, the ring beating
constexpr int BED_SOON     = 30;  // the bedtime chip in amber from then on
}   // namespace

void CadranChildActivity::onContentAvailable()
{
    klog::debug("cadran_child", "CadranChildActivity: opened");
    frame_stats_flow::set_screen("activity/cadran_child");
    auto* frame = dynamic_cast<aurore::AppletFrame*>(this->getContentView());
    if (frame) frame->addView(cadran::make_glow(640.0f, 330.0f, 330.0f, "cadran/glow_strong"), 0);
    // The mark and the title; at the right, the parent's keys, small (the
    // footer keeps the child's own, alone).
    cadran::style_header(frame, nullptr, "", false, false);
    if (aurore::Box* header = frame ? frame->getHeader() : nullptr) {
        auto* keys = new aurore::Box(aurore::Axis::ROW);
        keys->setAlignItems(aurore::AlignItems::CENTER);
        keys->setMarginRight(16);
        for (const auto& [letter, text] : { std::pair<const char*, std::string>{ "A", "playguard/cadran/child/back"_i18n },
                                            { "Y", "playguard/cadran/child/extra"_i18n } }) {
            aurore::Box* bubble = cadran::kit::key(letter);
            bubble->setMarginLeft(18);
            bubble->setMarginRight(8);
            keys->addView(bubble);
            auto* label = new aurore::Label();
            label->setText(text);
            label->setFontSize(15);
            label->setFontScaled(false);
            label->setSingleLine(true);
            label->setThemeColor("textColor", "cadran/text2");
            keys->addView(label);
        }
        header->addView(keys, 1);
    }

    ring->setShowLeft(true);
    ring->setTip(true);     // where the time is, a point of light at the arc's end
    ring->setRolls(true);   // the minutes roll as they go
    ring->setValueSize(96);
    ring->setCaptionSize(22);
    // Already sized for the room: the larger text leaves it as it is.
    if (aurore::View* root = this->getView("child_root")) keep_size(root);

    // The screen itself takes the focus (highlight hidden): otherwise the
    // previous screen's focused button keeps its ring, drawn over this one.
    if (aurore::View* root = this->getView("child_root")) {
        root->setHideHighlight(true);
        aurore::Application::giveFocus(root);
        motion::reveal(root, 10.0f, 220);   // the ring and its chips rise into place
    }
    // Back to the parent's screens only with the PIN (none on the console: at once).
    this->getContentView()->registerAction("playguard/cadran/child/back"_i18n, aurore::BUTTON_A, [](aurore::View*) {
        if (!pin_lock::ask()) {
            ui::refuse(pin_lock::refusal_text());
            return true;
        }
        aurore::Application::popActivity();
        return true;
    }, true);
    this->getContentView()->registerAction("playguard/cadran/child/play"_i18n, aurore::BUTTON_B, [](aurore::View*) {
        MainActivity::quit();   // the lock was offered as this screen opened
        return true;
    });
    // Extra time from here, the parent by the child: the PIN, then the
    // amounts, and the child screen stays.
    const auto extra = [this](aurore::View*) {
        if (ui::refuse_read_only()) return true;
        PtState pt;
        pctl_play_timer_query(&pt);
        const int wd = ui::today_weekday();
        if (!pt.fw_supported || !pt.valid || pt.day_min[wd] == PT_DAY_NOLIMIT || ui::known_unlocked()) {
            ui::notify("playguard/cadran/child/no_extra"_i18n);
            return true;
        }
        if (!pin_lock::ask()) {
            ui::refuse(pin_lock::refusal_text());
            return true;
        }
        pt_flow::add_extra_time(pt, ui::guarded(this->alive, [this]() { this->refresh(); }));
        return true;
    };
    this->getContentView()->registerAction("playguard/cadran/child/extra"_i18n, aurore::BUTTON_Y, extra, true);
#if !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
    // The desktop build: the keyboard has no Ⓨ, so the Y key (as the main screen).
    this->getContentView()->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_Y), extra);
#endif

    // Parental controls still unlocked temporarily: offered to turn them back
    // on now (after the first frame), not as the child leaves.
    aurore::sync([]() { MainActivity::offer_relock(); });
    this->refresh();
    this->timer.setPeriod(5000);
    this->timer.setCallback([this]() { this->refresh(); });
    this->timer.start();
}

void CadranChildActivity::refresh()
{
    klog::verbose("cadran_child", "CadranChildActivity: refresh");
    // The weekday and the time of day below, read at one moment.
    ui::SameTime same;
    PtState pt;
    pctl_play_timer_query(&pt);
    const int today = ui::today_weekday();
    // As on Today (pt_logic::ring_state), in the child's words.
    const pt_logic::RingState st = pt_logic::ring_state(pt, today, ui::known_unlocked());
    std::string left = "—", caption = "";
    const int left_min = st.left;   // counting down: the minutes left
    const bool free = st.kind == pt_logic::RingState::FREE;   // no limit today: the bedtime alone stops play
    switch (st.kind) {
        case pt_logic::RingState::NO_PLAY:
            left = "playguard/cadran/today/no_play"_i18n;
            caption = st.unlocked ? "playguard/cadran/child/on_hold"_i18n : "playguard/cadran/today/today"_i18n;
            break;
        case pt_logic::RingState::ON_HOLD:
            left = ui::fmt_limit(st.limit);
            caption = "playguard/cadran/child/on_hold"_i18n;
            break;
        case pt_logic::RingState::FREE:
            left = "playguard/cadran/today/free"_i18n;
            caption = "playguard/cadran/today/no_limit"_i18n;
            break;
        case pt_logic::RingState::TIME_UP:
            // Suspended, or past the limit with the console only warning.
            left = ui::fmt_played(0);
            caption = aurore::getStr("playguard/cadran/child/of", ui::fmt_limit(st.limit)) + " · " + "playguard/cadran/today/time_up"_i18n;
            break;
        case pt_logic::RingState::COUNTING:
            left = ui::fmt_time_left(pt.remaining_ns);
            caption = aurore::getStr("playguard/cadran/child/of", ui::fmt_limit(st.limit));
            break;
        case pt_logic::RingState::IDLE:
            left = ui::fmt_limit(st.limit);
            caption = "playguard/cadran/today/today"_i18n;
            break;
        case pt_logic::RingState::UNKNOWN:
            break;
    }
    const float frac = st.fraction;
    // When it ends, by the clock, as Today says it (not after the bedtime
    // alarm: its chip says when); amber and the ring beating near the end.
    const LocalTime now = ui::local_now();
    const pt_logic::NextStop n = pt_logic::next_stop(now.hour * 60 + now.minute, left_min, pt.bed[today]);
    const bool ending = n.kind == pt_logic::NextStop::TIME_UP;
    // The bedtime before the time is up (or on a day without a limit, its
    // last hour): the ring counts down to it instead.
    const bool to_bed = pt_logic::counts_to_bed(n, left_min, free);
    if (to_bed) {
        left = ui::fmt_played((uint16_t)n.in);
        caption = "playguard/cadran/child/until_bed"_i18n;
    }
    const bool last = (ending || to_bed) && n.in <= LAST_MINUTES;
    ring->setFraction(frac);
    ring->setValue(left);
    ring->setCaption(caption);
    if (ending) ui::set_text(end_text, aurore::getStr("playguard/cadran/child/end", date::hh_mm(n.at)));
    end_icon->setThemeColor("color", last ? "cadran/amber" : "cadran/teal");
    end_text->setThemeColor("textColor", last ? "cadran/amber" : "cadran/text");
    ui::set_visible(end_chip.getView(), ending);
    // The beat of the last minutes, faster in the last one.
    ring->setPulse(last, last && n.in <= 1);
    // The time just up (seen counting before): the arc has emptied, the end
    // chip breathes once, then all is still.
    const bool up = st.kind == pt_logic::RingState::TIME_UP;
    if (up && this->was_counting && ending) motion::breathe(end_chip.getView(), 0.45f, 900);
    this->was_counting = st.kind == pt_logic::RingState::COUNTING;
    const bool bed = pt.bedtime_valid && pt.bedtime_enabled;
    ui::set_visible(bed_chip.getView(), bed);
    if (bed) {
        bedtime->setText(date::hh_mm(pt.bedtime_hour, pt.bedtime_minute));
        // Amber only once it is near: before, nothing calls for attention.
        const int until = (pt.bedtime_hour * 60 + pt.bedtime_minute - (now.hour * 60 + now.minute) + 24 * 60) % (24 * 60);
        const bool soon = until <= BED_SOON;
        bed_icon->setThemeColor("color", soon ? "cadran/amber" : "cadran/text2");
        bedtime->setThemeColor("textColor", soon ? "cadran/amber" : "cadran/text");
    }
    // What the console does then (When the time is up).
    time_up->setText(pt.valid && pt.alarm_only ? "playguard/cadran/child/warns"_i18n : "playguard/cadran/child/stops"_i18n);
}
