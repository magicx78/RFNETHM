// SPDX-License-Identifier: GPL-2.0-or-later
//
// Host-Test für hmu_frame.c und die Session-Logik von sink_hbrfeth.c.
// Läuft ohne ESP-IDF und ohne Hardware:  ./run.sh

#include <assert.h>
#include <string.h>
#include "../src/sink_hbrfeth.c"   // static-Funktionen testen

int stub_mutex_depth;
static int64_t now_us = 1000000;
int64_t esp_timer_get_time(void) { return now_us; }

static struct { uint8_t buf[1500]; size_t len; uint16_t port; } sent[16];
static int nsent;
ssize_t stub_sendto(int s, const void *b, size_t n, int f, const struct sockaddr *a, socklen_t l)
{
    (void)s; (void)f; (void)l;
    assert(nsent < 16 && n <= sizeof(sent[0].buf));
    memcpy(sent[nsent].buf, b, n);
    sent[nsent].len  = n;
    sent[nsent].port = ntohs(((const struct sockaddr_in *)a)->sin_port);
    nsent++;
    return (ssize_t)n;
}

// ── Nachbauten der Nachbar-Module ──────────────────────────────────────
static uint8_t tx_buf[1500]; static size_t tx_len; static int resets;
esp_err_t bridge_tx_to_source(sink_t *w, const uint8_t *d, size_t n)
{ (void)w; assert(stub_mutex_depth == 0); memcpy(tx_buf, d, n); tx_len = n; return ESP_OK; }
esp_err_t source_uart_recover_after_hbrfeth_reset(void) { resets++; return ESP_OK; }
bool net_is_connected(void) { return true; }
static hm_led_state_t led; static int resumes, forgets;
void hm_led_set(bool r, bool g, bool b, hm_led_src_t s) { led.red = r; led.green = g; led.blue = b; led.src = s; }
void hm_led_set_bits(uint8_t v, hm_led_src_t s) { hm_led_set(v & 1, v & 2, v & 4, s); }
bool hm_led_resume_host(void) { resumes++; return false; }
void hm_led_forget_host(void) { forgets++; led.src = HM_LED_SRC_BOOT; }
void hm_led_get_state(hm_led_state_t *o) { *o = led; }

// ── Helfer ─────────────────────────────────────────────────────────────
#define IP_A 0x0100000Au
#define IP_B 0x0200000Au
static void rx(uint32_t ip, uint16_t port, uint8_t type, const void *pl, size_t n)
{
    uint8_t p[1500] = { type, 0x42 };
    memcpy(p + 2, pl, n);
    uint16_t crc = hmu_crc16(p, 2 + n);
    p[2 + n] = crc >> 8; p[3 + n] = crc & 0xff;
    handle_packet(p, n + 4, ip, port);
    assert(stub_mutex_depth == 0);
}
static void reset_all(void)
{
    sink_hbrfeth_init(0); nsent = 0; resumes = forgets = resets = 0; tx_len = 0;
    memset(&led, 0, sizeof(led)); S.started_flag = true;
}
static const uint8_t V2_NEW[] = { 2, 0 };
#define CHECK_CRC(m) assert(hmu_crc16((m).buf, (m).len - 2) == (((m).buf[(m).len-2] << 8) | (m).buf[(m).len-1]))

static void test_connect_and_frames(void)
{
    reset_all();
    rx(IP_A, 5000, T_CONNECT, V2_NEW, 2);
    assert(nsent == 1 && sent[0].port == 5000 && sent[0].len == 7);
    assert(sent[0].buf[0] == T_CONNECT && sent[0].buf[2] == 2 && sent[0].buf[3] == 0x42);
    uint8_t ep = sent[0].buf[4]; assert(ep != 0); CHECK_CRC(sent[0]);

    uint8_t mod[] = { 0xfd, 0, 3, 0xfe, 1, 1, 0xaa, 0xbb };
    on_rx(&S.self, mod, sizeof(mod));               // vor StartConn: nichts senden
    assert(nsent == 1 && S.stats.tx_dropped_not_started == 1);
    rx(IP_A, 5000, T_STARTCONN, "", 0);
    on_rx(&S.self, mod, sizeof(mod));
    assert(nsent == 2 && sent[1].buf[0] == T_FRAME && sent[1].len == sizeof(mod) + 4);
    assert(!memcmp(sent[1].buf + 2, mod, sizeof(mod))); CHECK_CRC(sent[1]);
    rx(IP_A, 5000, T_FRAME, mod, sizeof(mod));
    assert(tx_len == sizeof(mod) && !memcmp(tx_buf, mod, tx_len));

    // Kernel-Reconnect: neuer Port, alte Endpoint-ID → Session läuft weiter.
    uint8_t resume[] = { 2, ep };
    rx(IP_A, 5001, T_CONNECT, resume, 2);
    assert(S.stats.active_clients == 1 && sent[2].buf[4] == ep && resumes == 1);
    on_rx(&S.self, mod, sizeof(mod));
    assert(nsent == 4 && sent[3].port == 5001);
}

static void test_malformed_connect_keeps_session(void)
{
    reset_all();
    rx(IP_A, 5000, T_CONNECT, V2_NEW, 2);
    rx(IP_A, 5000, T_STARTCONN, "", 0);
    int before = nsent;
    rx(IP_A, 6000, T_CONNECT, "", 0);
    rx(IP_A, 6000, T_CONNECT, "\x09\x01", 2);
    rx(IP_A, 6000, T_CONNECT, "\x02\x00\x00", 3);
    assert(nsent == before && S.stats.active_clients == 1 && S.stats.total_disconnects == 0);
    on_rx(&S.self, (const uint8_t *)"x", 1);
    assert(nsent == before + 1 && sent[before].port == 5000);
}

static void test_resume_after_own_reboot(void)
{
    reset_all();
    rx(IP_A, 5000, T_CONNECT, "\x02\x07", 2);
    assert(sent[0].buf[4] == 7);
    on_rx(&S.self, (const uint8_t *)"x", 1);        // ohne neues StartConn
    assert(nsent == 2);
}

static void test_led_reset_keepalive_limits(void)
{
    reset_all();
    rx(IP_A, 5000, T_CONNECT, V2_NEW, 2);
    rx(IP_A, 5000, T_LED, "\x05", 1);
    assert(led.red && !led.green && led.blue && led.src == HM_LED_SRC_HOST);
    rx(IP_A, 5000, T_LED, "\x02\x02", 2);           // falsche Länge
    assert(led.red && S.stats.led_cmds == 1);
    rx(IP_A, 5000, T_RESET, "", 0); assert(resets == 1);
    rx(IP_B, 5000, T_RESET, "", 0); assert(resets == 1);   // unbekannter Client

    nsent = 0; now_us += 1000000; keepalive_tick(NULL);
    assert(nsent == 1 && sent[0].buf[0] == T_KEEPALIVE && sent[0].len == 4);
    now_us += 6000000; keepalive_tick(NULL);
    assert(nsent == 1 && S.stats.active_clients == 0 && S.stats.keepalive_timeouts == 1);
    assert(led.red && !led.green && !led.blue);     // rot nach Timeout

    static uint8_t big[1500];
    nsent = 0;
    emit_typed(IP_A, 1, T_FRAME, 0, big, EMIT_MAX_PACKET - 4); assert(nsent == 1);
    emit_typed(IP_A, 1, T_FRAME, 0, big, EMIT_MAX_PACKET - 3); assert(nsent == 1);

    uint8_t bad[] = { T_CONNECT, 0, 2, 0, 0xde, 0xad };
    handle_packet(bad, sizeof(bad), IP_A, 1);
    assert(S.stats.bad_crc == 1 && S.stats.active_clients == 0);
}

// ── Codec ──────────────────────────────────────────────────────────────
static uint8_t got[HMU_MAX_PAYLOAD]; static size_t got_len; static int got_n;
static void cb(void *c, uint8_t dst, uint8_t cnt, const uint8_t *p, size_t n)
{ (void)c; assert(dst == 3 && cnt == 0xfd); memcpy(got, p, n); got_len = n; got_n++; }
static void test_codec(void)
{
    uint8_t pl[HMU_MAX_PAYLOAD], wire[HMU_MAX_FRAME_ESC];
    for (size_t i = 0; i < sizeof(pl); i++) pl[i] = (uint8_t)i;   // enthält 0xfc/0xfd
    hmu_decoder_t d; hmu_decoder_init(&d, cb, NULL);
    size_t lens[] = { 0, 1, 251, 252, 253, 511, 512 };
    for (size_t k = 0; k < sizeof(lens) / sizeof(lens[0]); k++) {
        int n = hmu_frame_encode(3, 0xfd, pl, lens[k], wire, sizeof(wire));
        assert(n > 0);
        for (int i = 1; i < n; i++) assert(wire[i] != HMU_MAGIC);
        got_n = 0;
        for (int i = 0; i < n; i++) hmu_decoder_feed(&d, wire + i, 1);   // byteweise
        assert(got_n == 1 && got_len == lens[k] && !memcmp(got, pl, got_len));
        hmu_decoder_feed(&d, wire, (size_t)n / 2);     // abgeschnitten, dann ganz
        hmu_decoder_feed(&d, wire, (size_t)n);
        assert(got_n == 2);
    }
    assert(hmu_frame_encode(3, 0, pl, HMU_MAX_PAYLOAD + 1, wire, sizeof(wire)) < 0);
}

int main(void)
{
    test_codec();
    test_connect_and_frames();
    test_malformed_connect_keeps_session();
    test_resume_after_own_reboot();
    test_led_reset_keepalive_limits();
    puts("ok: 5 Tests");
    return 0;
}
