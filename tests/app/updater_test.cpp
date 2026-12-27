// SPDX-License-Identifier: GPL-3.0-or-later
// The update check must never freeze a window. The check runs on a thread of its own, but something has to wait for
// that thread before the code it runs can go away: the plug-in does it when its last window closes
// (PluginView::unregisterClasses -> ~Updater -> join), on the DJ program's GUI thread. A check that hangs - a venue
// network that answers nothing, a captive portal, no internet - then holds that thread for as long as WinHTTP waits
// (up to 30 s for the answer alone), and Windows draws the host's window as "not responding" after 5 s.
// Client, 2026-12-27, after a gig: "DJAP in VDJ liep vast, geen GUI was te zien. melding: DJAP is not responding."
#include "check.h"
#include "updater.h"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>

#pragma comment(lib, "ws2_32.lib")

using namespace ap;
using clock_ = std::chrono::steady_clock;

namespace {

double secondsSince(clock_::time_point t) {
    return std::chrono::duration<double>(clock_::now() - t).count();
}

// A socket that listens and never answers. Windows completes the handshake from the backlog without an accept, so a
// client connects and sends, and then waits for an answer that never comes - a dead network, in one process.
class SilentServer {
public:
    SilentServer() {
        WSADATA w{};
        WSAStartup(MAKEWORD(2, 2), &w);
        sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        a.sin_port = 0; // any free port
        bind(sock_, reinterpret_cast<sockaddr*>(&a), sizeof a);
        int len = sizeof a;
        getsockname(sock_, reinterpret_cast<sockaddr*>(&a), &len);
        port_ = ntohs(a.sin_port);
        listen(sock_, 8);
    }
    ~SilentServer() {
        if (sock_ != INVALID_SOCKET) closesocket(sock_);
        WSACleanup();
    }
    SilentServer(const SilentServer&) = delete;
    SilentServer& operator=(const SilentServer&) = delete;
    std::string url() const { return "http://127.0.0.1:" + std::to_string(port_) + "/latest.json"; }
    bool ok() const { return sock_ != INVALID_SOCKET && port_ != 0; }

private:
    SOCKET sock_ = INVALID_SOCKET;
    unsigned short port_ = 0;
};

// Ending an Updater whose check hangs: it must give up at once, not wait for WinHTTP's timeouts.
void endsAHungCheck() {
    std::printf("-- a hung check is given up at once when the Updater goes away\n");
    SilentServer server;
    CHECK(server.ok());
    auto u = std::make_unique<Updater>();
    u->check(nullptr, server.url(), "0.1.0");
    // let it get as far as waiting for the answer (it is busy from the first moment; give the connection its time)
    const clock_::time_point start = clock_::now();
    while (u->busy() && secondsSince(start) < 3.0) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(u->busy()); // the server answers nothing: it cannot have finished
    const clock_::time_point t0 = clock_::now();
    u.reset(); // what the plug-in does on the GUI thread when its last window closes
    const double waited = secondsSince(t0);
    std::printf("   ending it took %.2f s (WinHTTP would wait 30 s for the answer)\n", waited);
    CHECK(waited < 2.0);
}

// The same while nothing runs, and twice over: ending must stay cheap and must not double-close the session.
void endsWhenIdle() {
    std::printf("-- ending an Updater that is not checking, and one check after another\n");
    SilentServer server;
    CHECK(server.ok());
    {
        const clock_::time_point t0 = clock_::now();
        Updater idle;
        CHECK(!idle.busy());
        CHECK(secondsSince(t0) < 1.0);
    }
    Updater u;
    for (int i = 0; i < 3; ++i) {
        u.check(nullptr, server.url(), "0.1.0");
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        CHECK(u.busy());
        const clock_::time_point t0 = clock_::now();
        u.cancel(); // the same stop, without ending the Updater
        const double waited = secondsSince(t0);
        std::printf("   check %d given up in %.2f s, state %s\n", i + 1, waited,
                    u.state() == Updater::State::Failed ? "failed" : "other");
        CHECK(waited < 2.0);
        CHECK(!u.busy());
    }
}

// A check that is given up says so, and the next one may start: the window's "Check now" still works afterwards.
void cancelLeavesItUsable() {
    std::printf("-- after a check is given up the next one may start\n");
    SilentServer server;
    CHECK(server.ok());
    Updater u;
    u.check(nullptr, server.url(), "0.1.0");
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    u.cancel();
    CHECK(!u.busy());
    CHECK(u.state() == Updater::State::Failed);
    CHECK(!u.error().empty());
    u.check(nullptr, server.url(), "0.1.0"); // the session handle of the first one must not stop this
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    CHECK(u.busy());
    const clock_::time_point t0 = clock_::now();
    u.cancel();
    CHECK(secondsSince(t0) < 2.0);
}

// --slow: how long a hung check runs when nobody gives it up - what the window used to wait for. WinHTTP has no
// other way out: the connection is made, the request goes out, and the answer never comes, so the call sits there
// until its receive timeout. Informational, so it is not in the suite (it takes that long by definition).
void howLongAHungCheckRuns() {
    std::printf("-- how long a hung check runs on its own (--slow)\n");
    SilentServer server;
    CHECK(server.ok());
    Updater u;
    const clock_::time_point t0 = clock_::now();
    u.check(nullptr, server.url(), "0.1.0");
    while (u.busy() && secondsSince(t0) < 120.0) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    std::printf("   it ended by itself after %.1f s (the receive timeout); error: %s\n", secondsSince(t0),
                u.error().c_str());
    CHECK(!u.busy());
}

} // namespace

int main(int argc, char** argv) {
    endsAHungCheck();
    endsWhenIdle();
    cancelLeavesItUsable();
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "--slow") howLongAHungCheckRuns();
    return test::finish("updater_test");
}
