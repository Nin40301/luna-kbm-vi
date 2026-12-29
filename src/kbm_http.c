/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_http.h"
#include "kbm_test.h"
#include "kbm_webui_gen.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

static int g_listen_fd = -1;
static volatile int g_http_run = 0;
static KbmApi *g_api;
static char g_body[96 * 1024];   /* v16: expanded GTA profile JSON */   /* only the server thread touches these */
static char g_req[4096];
static char g_post[32 * 1024 + 1];
static char g_diag[96 * 1024];
#define KBM_POST_MAX (sizeof(g_post) - 1)

static void send_all(int fd, const char *p, size_t n) {
    while (n > 0) {
        ssize_t w = send(fd, p, n, MSG_NOSIGNAL);
        if (w < 0) { if (errno == EINTR) continue; return; }
        p += w; n -= (size_t)w;
    }
}

static void respond(int fd, int status, const char *ctype, const char *body, size_t len) {
    char hdr[384];
    const char *reason = status == 200 ? "OK" : status == 204 ? "No Content" :
                         status == 400 ? "Bad Request" : status == 403 ? "Forbidden" : status == 404 ? "Not Found" : status == 413 ? "Payload Too Large" : "Error";
    int h = snprintf(hdr, sizeof(hdr),
        "HTTP/1.0 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
        "X-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n"
        "Cache-Control: no-store\r\nConnection: close\r\n\r\n",
        status, reason, ctype, len);
    send_all(fd, hdr, (size_t)h);
    if (len) send_all(fd, body, len);
}

/* v13: gearscan starts/stops a GTA memory snapshot and serves the dump, so
 * page, actions and download all require the session token (CSRF via <img>
 * and LAN snooping were possible before). Token is hex, safe in links. */
static int token_ok_qs(const char *qs) {
    if (!g_api->test_token) return 1;
    KbmQuery q;
    kbm_query_parse(qs, &q);
    return kbm_test_token_equal(g_api->test_token, kbm_query_get(&q, "token"));
}

/* v0.27 GTA VI gear finder page (read only diagnostics). Bilingual, no JS needed. */
static void gearscan_page(int fd, const char *qs) {
    if (!token_ok_qs(qs)) {
        respond(fd, 403, "text/plain; charset=utf-8",
                "gearscan protegido: abra pelo app LUNA ou F11 (token de sessão)", 64);
        return;
    }
    KbmQuery q;
    kbm_query_parse(qs, &q);
    const char *tok = kbm_query_get(&q, "token");
    if (!tok) tok = "";
    const char *act = kbm_query_get(&q, "do");
    if (!g_api->gearscan) { respond(fd, 404, "text/plain", "not available", 13); return; }
    int a = act && !strcmp(act, "start") ? 1 : act && !strcmp(act, "stop") ? 0 : -1;
    char st[160] = {0};
    g_api->gearscan(g_api->user, a, st, sizeof(st));
    char on[8] = "off", gst[24] = "?", cls[16] = "";
    unsigned snaps = 0, kb = 0;
    int inveh = -1;
    sscanf(st, "%7[^|]|%u|%u|%23[^|]|%d|%15s", on, &snaps, &kb, gst, &inveh, cls);
    int running = !strcmp(on, "on");
    const char *veh = inveh == 1 ? "in a vehicle / en un vehículo" : inveh == 0 ? "on foot / a pie" : "game not detected / juego no detectado";
    int n = snprintf(g_body, sizeof(g_body),
        "<!DOCTYPE html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width'>"
        "<meta http-equiv=refresh content='%s;url=/gearscan?token=%s'><title>GTA VI gear finder</title>"
        "<style>body{font:16px system-ui;background:#111;color:#eee;max-width:640px;margin:20px auto;padding:0 12px}"
        "a.b{display:inline-block;padding:10px 16px;margin:6px 6px 6px 0;border-radius:8px;background:#2a6;color:#fff;text-decoration:none}"
        "a.s{background:#a33}a.d{background:#36a}.k{color:#9ab}code{color:#fc6}</style></head><body>"
        "<h2>GTA VI gear finder <span class=k>(read only / solo lectura)</span></h2>"
        "<p>Recording / Grabando: <b>%s</b> &middot; snapshots: <b>%u</b> &middot; %u KB</p>"
        "<p class=k>GTA VI: %s &middot; %s%s%s</p>"
        "<p><a class=b href='/gearscan?do=start&token=%s'>Start (new file) / Empezar</a>"
        "<a class='b s' href='/gearscan?do=stop&token=%s'>Stop / Parar</a>"
        "<a class='b d' href='/gearscan.bin?token=%s'>Download / Descargar gearscan.bin</a></p>"
        "<p class=k>Only records while you sit in a vehicle. Nothing is written into the game. "
        "Saved to <code>%s</code>.<br>Solo graba cuando estás en un vehículo. No escribe nada en el juego.</p>"
        "</body></html>",
        a >= 0 ? "0" : "2", tok, running ? "ON" : "off", snaps, kb, gst, veh,
        inveh == 1 && cls[0] ? " &middot; class " : "", inveh == 1 ? cls : "",
        tok, tok, tok, g_api->gearscan_file ? g_api->gearscan_file : "");
    respond(fd, 200, "text/html; charset=utf-8", g_body, n > 0 ? (size_t)n : 0);
}

static void gearscan_file(int fd, const char *qs) {
    if (!token_ok_qs(qs)) {
        respond(fd, 403, "text/plain; charset=utf-8",
                "gearscan protegido: abra pelo app LUNA ou F11 (token de sessão)", 64);
        return;
    }
    int f = g_api->gearscan_file ? open(g_api->gearscan_file, O_RDONLY) : -1;
    struct stat sb;
    if (f < 0 || fstat(f, &sb)) { if (f >= 0) close(f); respond(fd, 404, "text/plain", "no recording yet", 16); return; }
    char hdr[256];
    int h = snprintf(hdr, sizeof(hdr), "HTTP/1.0 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %lld\r\n"
                     "Content-Disposition: attachment; filename=gearscan.bin\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                     (long long)sb.st_size);
    send_all(fd, hdr, (size_t)h);
    struct timeval tv = { 15, 0 };
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    long long left = sb.st_size;
    while (left > 0) {
        ssize_t r = read(f, g_body, sizeof(g_body));
        if (r <= 0) break;
        send_all(fd, g_body, (size_t)r);
        left -= r;
    }
    close(f);
}

/* Host must be an IP literal or localhost (DNS-rebinding guard); Origin,
 * when present, must be same-host. Returns 1 when acceptable. */
static int host_ok(const char *req) {
    const char *h = NULL;
    for (const char *l = req; *l; ++l) {
        if ((l == req || l[-1] == '\n') && !strncasecmp(l, "Host:", 5)) { h = l + 5; break; }
    }
    if (!h) return 1; /* HTTP/1.0 without Host: LAN tooling, token still gates */
    while (*h == ' ' || *h == '\t') ++h;
    char host[128]; size_t n = 0;
    while (h[n] && h[n] != '\r' && h[n] != '\n' && n + 1 < sizeof(host)) { host[n] = h[n]; ++n; }
    host[n] = 0;
    while (n && (host[n-1] == ' ' || host[n-1] == '\t')) host[--n] = 0;
    /* strip :port (not for [ipv6]) */
    if (host[0] != '[') { char *c = strrchr(host, ':'); if (c) *c = 0; }
    else { char *c = strchr(host, ']'); if (c) c[1] = 0; }
    int ok = !strcasecmp(host, "localhost") || !strcmp(host, "[::1]");
    if (!ok) { /* dotted IPv4 literal only */
        int parts = 0; const char *p = host;
        ok = 1;
        while (*p) {
            if (!isdigit((unsigned char)*p)) { ok = 0; break; }
            int v = 0, d = 0;
            while (isdigit((unsigned char)*p) && d < 4) { v = v * 10 + (*p++ - '0'); ++d; }
            if (v > 255 || d == 0 || d > 3) { ok = 0; break; }
            ++parts;
            if (*p == '.') { ++p; continue; }
            break;
        }
        ok = ok && parts == 4 && *p == 0;
    }
    if (!ok) return 0;
    /* Origin, if sent, must name the same host. */
    for (const char *l = req; *l; ++l) {
        if ((l == req || l[-1] == '\n') && !strncasecmp(l, "Origin:", 7)) {
            const char *o = l + 7;
            while (*o == ' ' || *o == '\t') ++o;
            const char *scheme = strstr(o, "://");
            if (!scheme) return 0;
            o = scheme + 3;
            size_t hl = strlen(host);
            if (strncasecmp(o, host, hl) != 0) return 0;
            char after = o[hl];
            if (after != 0 && after != ':' && after != '/' && after != '\r' && after != '\n') return 0;
            break;
        }
    }
    return 1;
}


/* v22 /hud page: web/hud.html embedded as KBM_HUD_HTML by
 * tools/embed_web.py (run by the build before compiling; the generated
 * header is not edited here). KBM_HUD_USE_FALLBACK swaps in a minimal
 * self-contained page that polls /api/hud_state, for builds where the
 * embed step has not run yet. */
#ifndef KBM_HUD_USE_FALLBACK
#define KBM_HUD_PAGE KBM_HUD_HTML
#define KBM_HUD_PAGE_LEN (sizeof(KBM_HUD_HTML) - 1)
#else
static const char KBM_HUD_FALLBACK_HTML[] =
    "<!DOCTYPE html><html lang=\"pt-BR\"><head><meta charset=\"utf-8\">"
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
    "<title>LUNA KBM VI - HUD</title><style>body{font:20px system-ui;background:#111;color:#eee;"
    "max-width:900px;margin:24px auto;padding:0 16px}h1{font-size:44px}.warn{color:#fde68a;"
    "border:2px solid #fde68a;border-radius:12px;padding:12px}li{margin:6px 0}code{color:#fc6}</style>"
    "</head><body><h1 id=\"ctx\">A pe</h1><p id=\"meta\">conectando...</p>"
    "<p class=\"warn\" id=\"manual\" hidden>Modo manual (END) ativo: confira se a camada bate "
    "com o veiculo. END cicla; menu PS/desconexao voltam para a pe.</p>"
    "<ul id=\"acts\"></ul><h2>Ajustes no GTA VI (uma vez)</h2><ul id=\"check\"></ul>"
    "<p>Segunda tela: le <code>/api/hud_state</code>. Nao e icone nativo dentro do jogo.</p>"
    "<script>const tok=new URLSearchParams(location.search).get('token')||'';"
    "const names={foot:'A pe',car:'Carro',moto:'Moto',bike:'Bicicleta',air:'Aviao/helicoptero',"
    "passenger:'Passageiro',ps_menu:'Menu PS',menu:'Menu do jogo',f7:'F7 modo stick'};"
    "async function poll(){try{const r=await fetch('/api/hud_state'+(tok?'?token='+encodeURIComponent(tok):''),"
    "{cache:'no-store'});const j=await r.json();"
    "document.getElementById('ctx').textContent=names[j.context]||j.context;"
    "document.getElementById('meta').textContent='camada '+j.layer_name+' - '+(j.manual_layer?'manual (END)':'automatica')"
    "+(j.aiming?' - mirando':'')+(j.raw_active?' - mira 1:1':'');"
    "document.getElementById('manual').hidden=!j.manual_layer;"
    "document.getElementById('acts').innerHTML=(j.actions||[]).slice(0,24).map(a=>"
    "'<li><b>'+a.keys.filter(Boolean).join(' / ')+'</b> '+a.id+'</li>').join('');"
    "document.getElementById('check').innerHTML=(j.checklist||[]).map(c=>"
    "'<li>'+c.label+' = <b>'+c.value+'</b></li>').join('');"
    "}catch(e){document.getElementById('meta').textContent='sem conexao com a LUNA';}"
    "setTimeout(poll,300);}poll();</script></body></html>";
#define KBM_HUD_PAGE KBM_HUD_FALLBACK_HTML
#define KBM_HUD_PAGE_LEN (sizeof(KBM_HUD_FALLBACK_HTML) - 1)
#endif

static void handle(int fd) {
    struct timeval tv = { 2, 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#ifdef SO_NOSIGPIPE
    int one = 1; setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
    struct timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0);
    size_t got = 0;
    while (got + 1 < sizeof(g_req)) {
        struct timespec tn; clock_gettime(CLOCK_MONOTONIC, &tn);
        long elapsed_ms = (tn.tv_sec - t0.tv_sec) * 1000 + (tn.tv_nsec - t0.tv_nsec) / 1000000;
        if (elapsed_ms > 5000) return; /* slowloris: absolute deadline */
        long remain = 5000 - elapsed_ms;
        struct timeval rtv = { remain / 1000, (remain % 1000) * 1000 };
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rtv, sizeof(rtv));
        ssize_t r = recv(fd, g_req + got, sizeof(g_req) - 1 - got, 0);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        got += (size_t)r;
        g_req[got] = 0;
        if (strstr(g_req, "\r\n\r\n") || strstr(g_req, "\n\n")) break;
    }
    g_req[got] = 0;
    if (!strstr(g_req, "\r\n\r\n") && !strstr(g_req, "\n\n")) {
        respond(fd, 400, "text/plain", "incomplete request", 18);
        return;
    }
    char method[8] = {0}, target[2048] = {0};
    if (sscanf(g_req, "%7s %2047s", method, target) != 2) { respond(fd, 400, "text/plain", "bad request", 11); return; }
    if (!host_ok(g_req)) { respond(fd, 400, "text/plain", "bad host", 8); return; }
    if (!strcmp(method, "OPTIONS")) { respond(fd, 204, "text/plain", "", 0); return; }
    char *qs = strchr(target, '?');
    if (qs) *qs++ = 0;
    if (!strcmp(method, "POST")) {
        if (strcmp(target, "/api/import")) { respond(fd, 404, "text/plain", "not found", 9); return; }
        if (g_api->test_token) {
            KbmQuery iq; kbm_query_parse(qs, &iq);
            if (!kbm_test_token_equal(g_api->test_token, kbm_query_get(&iq, "token"))) {
                const char *m = "{\"ok\":false,\"error\":\"sessão somente leitura: abra os ajustes pelo app LUNA ou F11\"}";
                respond(fd, 400, "application/json", m, strlen(m)); return;
            }
        }
        char *hend = strstr(g_req, "\r\n\r\n");
        size_t hlen = hend ? (size_t)(hend - g_req) + 4 : 0;
        if (!hend) { hend = strstr(g_req, "\n\n"); hlen = hend ? (size_t)(hend - g_req) + 2 : 0; }
        if (!hend) { respond(fd, 400, "text/plain", "bad request", 11); return; }
        long clen = -1;
        for (char *l = strchr(g_req, '\n'); l && l < g_req + hlen; l = strchr(l, '\n')) {
            ++l;
            if (!strncasecmp(l, "Content-Length:", 15)) {
                if (clen >= 0) { respond(fd, 400, "text/plain", "duplicate Content-Length", 24); return; }
                const char *v = l + 15;
                while (*v == ' ' || *v == '\t') ++v;
                if (!isdigit((unsigned char)*v)) { respond(fd, 400, "text/plain", "bad Content-Length", 18); return; }
                char *end; errno = 0; clen = strtol(v, &end, 10);
                while (*end == ' ' || *end == '\t') ++end;
                if (errno == ERANGE || (*end != '\r' && *end != '\n' && *end != 0)) {
                    respond(fd, 400, "text/plain", "bad Content-Length", 18); return;
                }
            }
        }
        if (clen < 0) { respond(fd, 400, "text/plain", "Content-Length required", 23); return; }
        if ((size_t)clen > KBM_POST_MAX) { respond(fd, 413, "text/plain", "profile too large (max 32 KB)", 29); return; }
        size_t have = got > hlen ? got - hlen : 0;
        if (have > (size_t)clen) have = (size_t)clen;
        memcpy(g_post, g_req + hlen, have);
        while (have < (size_t)clen) {
            struct timespec tn; clock_gettime(CLOCK_MONOTONIC, &tn);
            long elapsed_ms = (tn.tv_sec - t0.tv_sec) * 1000 + (tn.tv_nsec - t0.tv_nsec) / 1000000;
            if (elapsed_ms > 10000) { respond(fd, 400, "text/plain", "body too slow", 13); return; }
            long remain = 10000 - elapsed_ms;
            struct timeval rtv = { remain / 1000, (remain % 1000) * 1000 };
            setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rtv, sizeof(rtv));
            ssize_t r = recv(fd, g_post + have, (size_t)clen - have, 0);
            if (r < 0 && errno == EINTR) continue;
            if (r <= 0) break;
            have += (size_t)r;
        }
        if (have < (size_t)clen) { respond(fd, 400, "text/plain", "incomplete body", 15); return; }
        g_post[have] = 0;
        int st = kbm_api_import(g_api, g_post, have, g_body, sizeof(g_body));
        respond(fd, st, "application/json", g_body, strlen(g_body));
        return;
    }
    if (strcmp(method, "GET")) { respond(fd, 400, "text/plain", "GET or POST only", 16); return; }
    if (!strcmp(target, "/") || !strcmp(target, "/index.html")) {
        respond(fd, 200, "text/html; charset=utf-8", KBM_WEBUI_HTML, sizeof(KBM_WEBUI_HTML) - 1);
    } else if (!strcmp(target, "/play") || !strcmp(target, "/play.html")) {
        respond(fd, 200, "text/html; charset=utf-8", KBM_PLAY_HTML, sizeof(KBM_PLAY_HTML) - 1);
    } else if (!strcmp(target, "/test") || !strcmp(target, "/test.html")) {
        respond(fd, 200, "text/html; charset=utf-8", KBM_TEST_HTML, sizeof(KBM_TEST_HTML) - 1);
    } else if (!strcmp(target, "/hud") || !strcmp(target, "/hud.html")) {
        respond(fd, 200, "text/html; charset=utf-8", KBM_HUD_PAGE, KBM_HUD_PAGE_LEN);
    } else if (!strcmp(target, "/api/ping")) {
        /* v13 launcher handshake: identity only, no state/keys/token. Lets the
         * launcher tell "bridge already running" from "something else on 8099". */
        char ping[160];
        int pn = snprintf(ping, sizeof(ping),
            "{\"ok\":true,\"app\":\"luna-kbm-vi\",\"proto\":1,\"version\":\"%s\"}",
            g_api->rt && g_api->rt->version ? g_api->rt->version : "?");
        respond(fd, 200, "application/json", ping, pn > 0 ? (size_t)pn : 0);
    } else if (!strcmp(target, "/api/state")) {
        KbmQuery q;
        kbm_query_parse(qs, &q);
        int n = kbm_api_state_json(g_api, kbm_query_get(&q, "edit"), g_body, sizeof(g_body));
        if (n < 0) respond(fd, 500, "text/plain", "state too large", 15);
        else respond(fd, 200, "application/json", g_body, (size_t)n);
    } else if (!strcmp(target, "/gearscan")) {
        gearscan_page(fd, qs);
    } else if (!strcmp(target, "/gearscan.bin")) {
        gearscan_file(fd, qs);
    } else if (!strcmp(target, "/api/diag")) {
        if (g_api->test_token) {
            KbmQuery dq; kbm_query_parse(qs, &dq);
            if (!kbm_test_token_equal(g_api->test_token, kbm_query_get(&dq, "token"))) {
                const char *m = "diagnóstico protegido: abra pelo app LUNA ou F11 (token de sessão)";
                respond(fd, 400, "text/plain; charset=utf-8", m, strlen(m));
                return;
            }
        }
        int n = kbm_api_diag(g_api, g_diag, sizeof(g_diag));
        respond(fd, 200, "text/plain; charset=utf-8", g_diag, n > 0 ? (size_t)n : 0);
    } else if (!strncmp(target, "/api/", 5)) {
        KbmQuery q;
        kbm_query_parse(qs, &q);
        int st = kbm_api_command(g_api, target, &q, g_body, sizeof(g_body));
        respond(fd, st, "application/json", g_body, strlen(g_body));
    } else {
        respond(fd, 404, "text/plain", "not found", 9);
    }
}

static void *server_thread(void *unused) {
    (void)unused;
    while (g_http_run) {
        struct pollfd p = { g_listen_fd, POLLIN, 0 };
        int r = poll(&p, 1, 500);
        if (r <= 0) continue;
        int fd = accept(g_listen_fd, NULL, NULL);
        if (fd < 0) continue;
        handle(fd);
        shutdown(fd, SHUT_RDWR);
        close(fd);
    }
    close(g_listen_fd);
    g_listen_fd = -1;
    return NULL;
}

int kbm_http_start(int port, KbmApi *api) {
    g_api = api;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    struct sockaddr_in sin;
    memset(&sin, 0, sizeof(sin));
    sin.sin_family = AF_INET;
    sin.sin_port = htons((uint16_t)port);
    sin.sin_addr.s_addr = htonl(INADDR_ANY);
    /* Retry bind ~10 s: a previous bridge socket may still be closing
     * when Miguel reopens the app without a clean reboot. */
    int bound = 0;
    for (int i = 0; i < 20 && !bound; i++) {
        if (bind(fd, (struct sockaddr *)&sin, sizeof(sin)) == 0) bound = 1;
        else usleep(500000);
    }
    if (!bound || listen(fd, 8) != 0) { close(fd); return -1; }
    g_listen_fd = fd;
    g_http_run = 1;
    pthread_t t;
    if (pthread_create(&t, NULL, server_thread, NULL) != 0) { g_http_run = 0; close(fd); g_listen_fd = -1; return -1; }
    pthread_detach(t);
    return 0;
}

void kbm_http_stop(void) { g_http_run = 0; }
