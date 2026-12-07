// lingering — threads that did not end in time, kept to be joined later.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
//
// A thread is never detached (on the console detach() throws and ends
// PlayGuard) and never leaked in a heap object nobody can reach: one still in
// a blocking call (a connection, an address lookup) at the end of its owner's
// wait goes here, with the test that tells it has ended. `reap()` joins the
// ones that have, so each is joined once it ends, and the program's exit
// (`drain`) joins what it can and says what it leaves.
#pragma once
#include <chrono>
#include <cstddef>
#include <functional>
#include <thread>

namespace lingering {

// Takes `thread`, which must be joinable. `finished` is called from any
// thread, without a lock held, and must be true only once `thread` no longer
// touches anything of its owner's (it may still be returning). `what` names
// the thread in the log and must outlive the program (a literal).
void keep(std::thread&& thread, std::function<bool()> finished, const char* what);

// Joins every kept thread that has ended; returns how many remain.
std::size_t reap();

// How many are kept.
std::size_t pending();

// `reap()` repeatedly, for at most `budget`; what is still running after that
// is logged (Warning) and stays kept: it ends with the process. Returns how
// many remain.
std::size_t drain(std::chrono::milliseconds budget);

}   // namespace lingering
