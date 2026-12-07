// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/forwarder_flow_shared.hpp"

#include <algorithm>
#include <cstdio>
#include <format>
#include <memory>
#include <mutex>
#include <aurore.hpp>

#include <aurore/cadran/ui/cadran_modal.hpp>

#include "action/forwarder_flow.hpp"
#include "action/game_icons.hpp"
#include "action/hbmenu_lock.hpp"
#include "action/history_flow.hpp"
#include "action/pin_lock.hpp"
#include "action/title_names.hpp"
#include "app.hpp"
#include "core/forwarder.h"
#include "core/forwarder_pack.h"
#include "core/gate.h"
#include "ui/play_ui.hpp"
#include "util/forwarder_gate.hpp"
#include "util/forwarder_icon.hpp"
#include "util/forwarder_library.hpp"
#include "util/paths.hpp"
#include "util/perf.hpp"
#include "util/sha256.hpp"

using namespace aurore::literals;

namespace forwarder_flow::detail
{

// "/switch/…" under the SD card's root as the app reads it.
std::string on_sd(const std::string& sd_path)
{
    const std::string root = paths::sd_root();
    return root == "/" ? sd_path : root + sd_path;
}

bool nro_exists(const std::string& sdmc)
{
    const std::string p = nro::sd_path(sdmc);
    return !p.empty() && paths::file_exists(on_sd(p));
}

// The argv a forwarder hands its .nro: its path, quoted when it holds a
// space (libnx splits the argv there), as sphaira writes it.
std::string argv_of(const std::string& sdmc)
{
    return sdmc.contains(' ') ? "\"" + sdmc + "\"" : sdmc;
}

// The detail the history keeps: the name, and the program ID.
std::string history_label(const std::string& name, uint64_t id)
{
    return name + " (" + forwarders::hex_id(id) + ")";
}

// What a forwarder is built from: the .nro's icon and NACP. PlayGuard's own
// falls back to the icon it ships with when its .nro cannot be read (the
// desktop has none).
bool assets_of(const std::string& sdmc, bool self, nro::Info& info, std::string& error)
{
    const std::string path = nro::sd_path(sdmc);
    const bool read = !path.empty() && nro::read(on_sd(path), info);
    if (self) {
        // Its .nro's icon, else the app's own (a build without one).
        info.icon = forwarder_icon::normalize(info.icon);
        if (info.icon.empty()) {
            std::string icon;
            if (paths::read_file(AURORE_ASSET("img/home_icon.jpg"), icon))
                info.icon = forwarder_icon::normalize(std::vector<uint8_t>(icon.begin(), icon.end()));
        }
        // Its version, as the HOME menu's data management shows it.
        if (info.version.empty()) {
            if (info.nacp.size() < nro::NACP_SIZE) info.nacp.assign(nro::NACP_SIZE, 0);
            const std::string v = app::version();
            std::copy(v.begin(), v.begin() + (long)std::min<size_t>(v.size(), 0xF), info.nacp.begin() + 0x3060);
        }
        return nro::icon_usable(info.icon);
    }
    if (!read) {
        error = aurore::getStr("playguard/forwarders/nro_unreadable", path.empty() ? sdmc : path);
        return false;
    }
    // As sphaira does: another size or a PNG made a 256 x 256 JPEG, and so
    // is one with EXIF data or progressive coding; none at all, a stand-in
    // (the controller of img/emoji).
    info.icon = forwarder_icon::normalize(info.icon);
    if (info.icon.empty()) {
        std::string png;
        if (paths::read_file(AURORE_ASSET("img/emoji/1f3ae.png"), png))
            info.icon = forwarder_icon::placeholder(std::vector<uint8_t>(png.begin(), png.end()));
    }
    if (!nro::icon_usable(info.icon)) {
        error = aurore::getStr("playguard/forwarders/no_icon", path);
        return false;
    }
    return true;
}

Gate gate_nro()
{
    // Worked out once per run: the romfs gate is read and hashed, the card's
    // two copies compared with it, one time (two reads of the romfs file and
    // four of the card cost over half a second at start-up). A later call
    // gets the same answer as long as the pinned file is still there; one
    // that went missing is written again. Called from the UI thread and from
    // the start-up write (write_later), so one at a time.
    static std::mutex lock;
    static Gate       known;
    static std::string known_file;   // the pinned file on the card
    static bool       have = false;
    std::lock_guard<std::mutex> guard(lock);
    perf::Timed timed("gate_nro");
    if (have && (!known.pinned || paths::file_exists(known_file))) {
        aurore::Logger::verbose("forwarders: the gate is already known ({})", known.path);
        return known;
    }
    Gate g;
    std::string bundled;
    bool        read = false;
    {
        perf::Timed t("gate_nro: romfs read");
        read = paths::read_file(AURORE_ASSET("gate/gate.nro"), bundled) && !bundled.empty();
    }
    if (read) {
        {
            perf::Timed t("gate_nro: sha256");
            Sha256 h;
            h.update(bundled);
            g.sha256 = h.digest();
        }
        std::string hex;
        for (size_t i = 0; i < 8; i++) hex += std::format("{:02x}", g.sha256[i]);
        const std::string pinned = paths::data_dir() + "/gate-" + hex + ".nro";
        const std::string plain = paths::data_dir() + "/" + GATE_NRO_NAME;
        aurore::Logger::debug("forwarders: the bundled gate is {} bytes, {}", bundled.size(), hex);
        // Written when missing or not this one (a file changed on the card is
        // put back: the loader would refuse it).
        const auto put = [&bundled](const std::string& path, std::string* err) {
            perf::Timed t("gate_nro: card file");
            std::string on_card;
            if (paths::read_file(path, on_card) && on_card == bundled) {
                aurore::Logger::verbose("forwarders: {} is the bundled gate already", path);
                return true;
            }
            aurore::Logger::debug("forwarders: {} written ({} bytes)", path, bundled.size());
            return paths::ensure_dir(paths::data_dir()) && paths::atomic_write(path, bundled, err);
        };
        std::string err;
        if (put(pinned, &err)) {
            g.path = nro::sdmc_path(pinned);
            g.pinned = true;
            if (!put(plain, &err)) aurore::Logger::warning("forwarders: {} not written ({})", GATE_NRO_NAME, err);
            known = g;
            known_file = pinned;
            have = true;
            return g;
        }
        aurore::Logger::warning("forwarders: the gate not written ({}): PlayGuard is the gate", err);
    } else {
        aurore::Logger::info("forwarders: this build carries no gate: PlayGuard is the gate");
    }
    g.path = self_nro();
    // Not kept: the card may take the write next time.
    return g;
}

void tidy_gates(const std::string& current)
{
    perf::Timed timed("tidy_gates");
    std::vector<std::string> used = { current };
    for (const forwarders::Made& m : forwarders::list())
        if (m.pin) used.push_back(m.gate);
    int removed = 0;
    for (const std::string& f : paths::list_files(paths::data_dir(), ".nro")) {
        if (!f.starts_with("gate-")) continue;
        const std::string sdmc = nro::sdmc_path(paths::data_dir() + "/" + f);
        if (std::ranges::contains(used, sdmc)) continue;
        if (std::remove((paths::data_dir() + "/" + f).c_str()) == 0) {
            aurore::Logger::info("forwarders: {} no longer used", f);
            removed++;
        }
    }
    aurore::Logger::debug("forwarders: {} gate file(s) removed, {} still used", removed, used.size());
}

// Builds and installs `m` from its .nro; says how it went (`done_text`, the
// change history's `kind`), only when it fails with `quiet`. Protected with
// the PIN, it goes through the gate as it is now (gate_nro).
bool install(const forwarders::Made& m, bool self, const char* kind, const std::string& done_text, bool quiet)
{
    // In the diagnostic report's timings: the whole of it (the .nro read,
    // its icon, the gate), and the package built and written (below).
    perf::Timed timed("forwarder install");
    // Made again without the PIN in place of one protected with it (the
    // same .nro and argv: the same ID): the PIN first, whatever "Protect
    // PlayGuard with the PIN" says, as set_pin's turning it off asks.
    forwarders::Made before;
    if (!m.pin && forwarders::find(forwarder_id(m.nro.c_str(), m.argv.c_str()), &before) && before.pin &&
        !pin_lock::confirm()) {
        ui::refuse(pin_lock::refusal_text());
        return false;
    }
    nro::Info info;
    std::string error;
    if (!assets_of(m.nro, self, info, error)) {
        ui::error("playguard/forwarders/add_err"_i18n, error);
        return false;
    }
    // Its icon from PlayGuard's library, or from the album when it has one
    // still there.
    if (!m.icon.empty()) {
        std::string bytes;
        std::vector<uint8_t> icon;
        if (forwarder_library::is_ref(m.icon)) {
            const std::string id = forwarder_library::id_of(m.icon);
            if (!id.empty() && paths::read_file(std::string(AURORE_ASSET("")) + forwarder_library::asset_of(id), bytes))
                icon = forwarder_icon::normalize(std::vector<uint8_t>(bytes.begin(), bytes.end()));
        } else {
            const std::string p = nro::sd_path(m.icon);
            if (!p.empty() && paths::read_file(on_sd(p), bytes))
                icon = forwarder_icon::from_screenshot(std::vector<uint8_t>(bytes.begin(), bytes.end()), m.icon_x);
        }
        if (nro::icon_usable(icon)) info.icon = icon;
        else aurore::Logger::warning("forwarders: {} unreadable, the .nro's icon instead", m.icon);
    }
    // Protected: the badge over it, on the HOME menu as in the list.
    if (m.pin) {
        std::string badge;
        if (paths::read_file(std::string(AURORE_ASSET("")) + forwarder_library::BADGE, badge)) {
            const std::vector<uint8_t> icon =
                forwarder_icon::with_badge(info.icon, std::vector<uint8_t>(badge.begin(), badge.end()));
            if (nro::icon_usable(icon)) info.icon = icon;
        }
    }
    forwarders::Made made = m;
    made.loader = loader_id();   // the loader it is built with now
    made.badge = m.pin ? badge_id() : "";   // and the badge it carries
    std::string gate_argv;
    Gate gate;
    if (made.pin) {
        gate = gate_nro();
        made.gate = gate.path;
        if (made.gate.empty() || !nro_exists(made.gate)) {
            ui::error("playguard/forwarders/add_err"_i18n, "playguard/forwarders/self_unknown"_i18n);
            return false;
        }
        // Its rules in the gate's argv, in the forwarder (core/gate.h's
        // GateRules): the SD card's files no longer say them.
        gate_argv = forwarder_gate::argv_for(made.gate, forwarder_gate::rules_of(made, pause_rule()), made.argv);
        made.carried = true;
    } else {
        made.gate.clear();
        made.free_days = made.free2_days = 0;
        made.limit = made.carried = false;
        made.verified = false;   // seen working through the gate: again once protected again
    }
    const ForwarderSpec spec = {
        made.nro.c_str(), made.argv.c_str(), made.pin ? made.gate.c_str() : nullptr,
        made.pin ? gate_argv.c_str() : nullptr, made.pin && gate.pinned ? gate.sha256.data() : nullptr,
        made.name.c_str(), made.author.c_str(),
        info.nacp.size() >= nro::NACP_SIZE ? info.nacp.data() : nullptr, info.icon.data(), info.icon.size(),
        (made.ask_user ? FWD_ASK_USER : 0u) | (made.screenshots ? 0u : FWD_NO_SCREENSHOT) | (made.video ? 0u : FWD_NO_VIDEO),
        made.version.c_str(),
    };
    u64 id = 0;
    Result rc;
    {
        perf::Timed built("forwarder build and write");
        rc = forwarder_install(&spec, &id);
    }
    if (R_SUCCEEDED(rc)) {
        made.id = id;
        made.gone = false;   // on the HOME menu again
        game_icons::forget(id);   // its icon as built now in the lists, not the one read before
        std::string werr;
        if (!forwarders::save(made, &werr)) aurore::Logger::warning("forwarders: not remembered ({})", werr);
        // A homebrew from now on, by this name, even once deleted.
        const u64 made_id = id;
        const std::string made_name = made.name;
        const bool own = self;
        aurore::sync([made_id, made_name, own]() { title_names::learn_forwarder(made_id, made_name, own); });
        if (kind) history_flow::record_event(kind, "", history_label(made.name, id));
        write_rules();
        hbmenu_lock::forwarder_notices();   // made again: off the bell
    } else {
        aurore::Logger::warning("forwarders: {} not installed ({})", made.nro, ui::rc_text(rc, false));
    }
    if (!quiet || R_FAILED(rc))
        ui::notify_result(rc, done_text.empty() ? aurore::getStr("playguard/forwarders/added", made.name) : done_text,
                          "playguard/forwarders/add_err"_i18n);
    return R_SUCCEEDED(rc);
}

namespace
{
constexpr int OPEN_MS = 300;   // the batch's dialog opening, before the first

struct Batch
{
    std::vector<Job> jobs;
    std::function<void(int, int)> finished;
    int made = 0, failed = 0;
    bool cancel = false;
    bool open = false;   // its dialog on screen
    aurore::Dialog* dialog = nullptr;
    cadran::Progress body;
};

void batch_next(std::shared_ptr<Batch> batch, size_t at)
{
    const size_t total = batch->jobs.size();
    if (at == total || batch->cancel) {
        const auto finish = [batch, total]() {
            if (batch->finished) batch->finished(batch->made, (int)total);
        };
        if (batch->open) {
            batch->open = false;
            batch->dialog->close(finish);
        } else {
            finish();
        }
        return;
    }
    if (batch->dialog) {
        batch->body.heading->setText(aurore::getStr("playguard/forwarders/batch_title", (int)at + 1, (int)total));
        batch->body.title->setText(batch->jobs[at].made.name);
        std::string detail = batch->made ? aurore::getStr("playguard/forwarders/batch_made", batch->made) : "";
        if (batch->failed)
            detail += (detail.empty() ? "" : " · ") + aurore::getStr("playguard/forwarders/batch_failed", batch->failed);
        batch->body.show((float)at / (float)total, detail);
        if (batch->failed) batch->body.detail->setThemeColor("textColor", "cadran/coral");
    }
    // On the UI thread, as the PIN install() may ask for; a frame between
    // two, so the dialog shows each one.
    auto step = [batch, at]() {
        if (!batch->cancel) {
            const Job& j = batch->jobs[at];
            if (install(j.made, j.self, j.kind, "", true)) batch->made++;
            else batch->failed++;
        }
        batch_next(batch, at + 1);
    };
    if (at || !batch->dialog) aurore::sync(step);
    else aurore::delay(OPEN_MS, step);
}
}   // namespace

void install_batch(std::vector<Job> jobs, std::function<void(int made, int total)> finished)
{
    if (jobs.empty()) {
        if (finished) finished(0, 0);
        return;
    }
    // Read-only mode and the PIN: asked once, for them all, before the
    // dialog (each install checks again, within the PIN's grace).
    const Result rc = core_change_allowed();
    if (R_FAILED(rc)) {
        ui::notify_result(rc, "", "playguard/forwarders/add_err"_i18n);
        if (finished) finished(0, (int)jobs.size());
        return;
    }
    auto batch = std::make_shared<Batch>();
    batch->jobs = std::move(jobs);
    batch->finished = std::move(finished);
    if (batch->jobs.size() > 1) {
        batch->body = cadran::progress_body("", "");
        ui::set_visible(batch->body.image, false);
        batch->dialog = new aurore::Dialog(batch->body.box);
        ui::add_cancel(batch->dialog, [batch]() {
            batch->cancel = true;
            batch->open = false;   // the dialog closes itself
        });
        batch->dialog->open();
        batch->open = true;
    }
    batch_next(batch, 0);
}

void install_many(const std::vector<forwarders_logic::Row>& rows, bool pin, const char* kind,
                  const std::string& done_text, std::function<void(bool)> done)
{
    std::vector<Job> jobs;
    for (const auto& r : rows) {
        forwarders::Made m = made_of(r);
        if (m.nro.empty()) continue;
        if (pin) m.pin = true;
        if (m.name.empty()) m.name = r.name;
        jobs.push_back({ m, r.self || m.nro == self_nro(), kind });
    }
    install_batch(std::move(jobs), [done_text, done](int made, int) {
        if (made > 0) ui::notify(aurore::getStr(done_text, made), ui::Toast::Done);
        if (done) done(made > 0);
    });
}

// The forwarder `row` remembered, or as the row says it (made here before
// PlayGuard remembered it).
forwarders::Made made_of(const forwarders_logic::Row& row)
{
    forwarders::Made m;
    if (!forwarders::find(row.id, &m)) {
        m.id = row.id;
        m.nro = row.nro;
        m.argv = argv_of(row.nro);
    }
    return m;
}

// Made here, still known (not PlayGuard's own when `with_self` is false).
std::vector<forwarders_logic::Row> made_rows(bool with_self)
{
    std::vector<forwarders_logic::Row> out;
    for (const auto& r : rows())
        if (r.state != forwarders_logic::State::Elsewhere && !r.nro.empty() && (with_self || !r.self)) out.push_back(r);
    return out;
}

// While the homebrew menu is locked, taking `row` away (deleting it, or its
// PIN: `what`) from the ways back: refused when it is the last one or
// PlayGuard's own (unlock first), confirmed in coral when others remain.
// `go` runs when it may go on.
void guard_way_back(const forwarders_logic::Row& row, const std::string& what, std::function<void()> go,
                    std::function<void()> stop)
{
    const std::vector<forwarders_logic::Row> all = rows();
    switch (forwarders_logic::way_back_guard(all, row, hbmenu_lock::locked())) {
        case forwarders_logic::Guard::Allowed: return go();
        case forwarders_logic::Guard::Refused:
            ui::notice("lock", ui::Check::Warn, "playguard/hbmenu/guard_title"_i18n,
                       aurore::getStr(row.self ? "playguard/hbmenu/guard_self" : "playguard/hbmenu/guard_last", row.name));
            return stop();
        case forwarders_logic::Guard::Confirm: {
            std::string others;
            for (const std::string& n : forwarders_logic::other_menus(all, row)) others += (others.empty() ? "" : ", ") + n;
            ui::confirm(aurore::getStr("playguard/hbmenu/guard_confirm", row.name, others), what, go, stop, true);
            return;
        }
    }
}

}   // namespace forwarder_flow::detail
