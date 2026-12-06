/*
    test_net.c - PS5JustDance
    Host test for the web controller listeners: runs the real network thread
    and talks to it with curl over HTTP and HTTPS (self-signed, hence -k).
*/

#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "net.h"

/* Mock log_write for host tests */
void log_write(const char *fmt, ...) { (void)fmt; }

#define HTTP  "http://127.0.0.1:18080"
#define HTTPS "https://127.0.0.1:18443"

static bool connected(int player) {
    stub_controller_state_t st[SCE_MOVE_MAX_PLAYERS];
    net_snapshot_controllers(st, NULL);
    return st[player].connected != 0;
}

int main(void) {
    signal(SIGPIPE, SIG_IGN);

    config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.udp_port = 19052;
    cfg.web_port = 18080;
    cfg.https_port = 18443;
    cfg.controller_timeout_ms = 5000;
    cfg.accel_scale = 1.0f;
    assert(net_start(&cfg) == 0);
    usleep(200000);

    /* HTTPS serves the page, which is larger than one read and ends by closing. */
    assert(system("curl -skf -m 5 " HTTPS "/ | grep -q 'applyLang();'") == 0);

    /* Two motion requests share one TLS session: the second transfer makes 0 new connections. */
    assert(system("curl -skf -m 5 -w '%{num_connects}' '" HTTPS "/api/m?p=1&az=9.8' '" HTTPS "/api/m?p=1&btn=4'"
                  " | grep -qx ok1ok0") == 0);
    assert(connected(1));

    /* A POST body is read up to its Content-Length. */
    assert(system("curl -skf -m 5 -d '{\"p\":3,\"az\":9.8}' " HTTPS "/api/motion | grep -qx ok") == 0);
    assert(connected(3));

    /* A client that speaks plain HTTP to the TLS port is dropped and the listener keeps working. */
    system("curl -s -m 2 http://127.0.0.1:18443/ >/dev/null");
    assert(system("curl -skf -m 5 '" HTTPS "/api/m?p=0' | grep -qx ok") == 0);

    /* The plain HTTP listener still behaves as before. */
    assert(system("curl -sf -m 5 " HTTP "/ | grep -q 'applyLang();'") == 0);
    assert(system("curl -sf -m 5 '" HTTP "/api/m?p=2' | grep -qx ok") == 0);
    assert(connected(2));

    net_stop();
    printf("test_net: ok\n");
    return 0;
}
