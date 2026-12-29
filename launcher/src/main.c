/* SPDX-License-Identifier: GPL-3.0-or-later
 * PS5 Control Hub — home-screen launcher (ShadowMountPlus title PPSA51258).
 *
 * Does one thing: hands /app0/luna-kbm.payload to the ELF loader that is
 * already running on the console (elfldr, 127.0.0.1:9021) — exactly what you
 * would otherwise do by hand from the PC — and shows a notification.
 * The bridge closes this launcher by itself a moment later (it sees this
 * title running and calls sceSystemServiceKillApp) and then opens its guided test
 * page (http://127.0.0.1:8099/test) in the PS5 browser. If the bridge is already
 * running, the same happens without starting it again.
 *
 * Only libkernel calls are used (no libc), so it does not depend on which
 * functions the boilerplate's clean-room libc.prx provides.
 *
 * Compatibility note: reaching main() already proves the fake-signed app was
 * accepted by the kstuff FPKG/FSELF contract in this boot.  If the icon does
 * not open at all, the failure is before this code (kstuff absent/not ready,
 * wrong kstuff file for the firmware, or a HEN without FPKG) and only the
 * external checklist/photo can separate those cases.  Once here, stable
 * LUNA-E0x codes separate payload, elfldr and bridge failures.
 */
#include <stddef.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>

int sceKernelSendNotificationRequest(int unk0, void *req, size_t size, int unk1);

#define ELF_PATH      "/app0/luna-kbm.payload"
#define ELFLDR_PORT   9021
#define BRIDGE_PORT   8099
#define MAX_ELF       (4u * 1024u * 1024u)

static uint8_t g_elf[MAX_ELF];

typedef struct { char unk[45]; char message[3075]; } NotifyRequest;

/* volatile so the compiler cannot turn it into a libc memset() call */
static void zero(void *p, size_t n) { volatile char *c = (volatile char *)p; while (n--) *c++ = 0; }

static void notify(const char *msg) {
    static NotifyRequest req;
    size_t i = 0;
    zero(&req, sizeof(req));
    while (msg[i] && i + 1 < sizeof(req.message)) { req.message[i] = msg[i]; ++i; }
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

static void sleep_ms(long ms) {
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static void set_timeouts(int fd, long sec) {
    struct timeval tv;
    tv.tv_sec = sec;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
}

/* connect to 127.0.0.1:port with bounded send/recv; returns fd or -1.
 * Loopback connect itself succeeds/refuses immediately; the timeouts bound
 * every later send/recv so the launcher never hangs mute on a dead peer. */
static int connect_local(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    set_timeouts(fd, 3);
    struct sockaddr_in sa;
    zero(&sa, sizeof(sa));
    sa.sin_len = sizeof(sa);
    sa.sin_family = AF_INET;
    sa.sin_port = (uint16_t)(((port & 0xff) << 8) | ((port >> 8) & 0xff));   /* htons */
    sa.sin_addr.s_addr = 0x0100007fu;                                         /* 127.0.0.1, network order */
    if (connect(fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) { close(fd); return -1; }
    return fd;
}

static long read_elf(void) {
    int fd = open(ELF_PATH, O_RDONLY, 0);
    if (fd < 0) return -1;
    long total = 0;
    for (;;) {
        ssize_t n = read(fd, g_elf + total, MAX_ELF - (size_t)total);
        if (n < 0) { close(fd); return -1; }
        if (n == 0) break;
        total += n;
        if ((size_t)total >= MAX_ELF) { close(fd); return -1; }
    }
    close(fd);
    if (total < 4 || g_elf[0] != 0x7f || g_elf[1] != 'E' || g_elf[2] != 'L' || g_elf[3] != 'F') return -1;
    return total;
}

/* 0 ok, -1 error, -2 timeout/no progress */
static int send_all(int fd, const uint8_t *p, long n) {
    while (n > 0) {
        ssize_t w = send(fd, p, (size_t)n, 0);
        if (w == 0) return -2;
        if (w < 0) return -1;
        p += w; n -= w;
    }
    return 0;
}

static int contains(const char *hay, long n, const char *needle) {
    long m = 0;
    while (needle[m]) ++m;
    for (long i = 0; i + m <= n; ++i) {
        long j = 0;
        while (j < m && hay[i + j] == needle[j]) ++j;
        if (j == m) return 1;
    }
    return 0;
}

/* v13 bridge handshake: 1 = LUNA bridge answered /api/ping with its identity,
 * 0 = nothing listening, -1 = something answered but is not (this) bridge. */
static int probe_bridge(void) {
    int fd = connect_local(BRIDGE_PORT);
    if (fd < 0) return 0;
    static const char req[] =
        "GET /api/ping HTTP/1.0\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n";
    char buf[512];
    long got = 0;
    if (send_all(fd, (const uint8_t *)req, (long)sizeof(req) - 1) != 0) {
        close(fd);
        return -1;
    }
    while (got < (long)sizeof(buf) - 1) {
        ssize_t r = recv(fd, buf + got, sizeof(buf) - 1 - (size_t)got, 0);
        if (r < 0) break;      /* recv timeout or error: judge what we have */
        if (r == 0) break;
        got += r;
        if (contains(buf, got, "luna-kbm-vi")) break;
    }
    close(fd);
    buf[got] = 0;
    return contains(buf, got, "\"app\":\"luna-kbm-vi\"") ? 1 : -1;
}

/* The bridge normally closes this title. If it cannot (error paths, sandbox
 * limits), do not loop mute forever: remind once, then keep waiting for the
 * user to close with the PS button (returning from main in a big-app title
 * is not a proven exit on this stack). */
static void wait_for_close(const char *reminder) {
    for (int i = 0;; ++i) {
        sleep_ms(1000);
        if (i == 29 && reminder) notify(reminder);
    }
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    int probe = probe_bridge();
    if (probe == 1) {
        notify("LUNA KBM VI: ja esta rodando, abrindo teste...");
        wait_for_close("LUNA KBM VI [LUNA-E05]: a LUNA respondeu, mas nao abriu a tela. Feche com o botao PS, abra de novo e foto se repetir.");
        return 0;
    }
    if (probe < 0) {
        /* Something owns 8099 but did not identify as this bridge (old build
         * or another service). Starting a second copy would fight for USB. */
        notify("LUNA KBM VI [LUNA-E05]: porta 8099 ocupada sem identificar a LUNA. Nao iniciei outra copia. Reinicie o PS5 e foto desta mensagem.");
        wait_for_close(NULL);
        return 0;
    }
    long n = read_elf();
    if (n < 0) {
        notify("LUNA KBM VI [LUNA-E01]: falta luna-kbm.payload no app. Reinstale o PKG.");
        wait_for_close(NULL);
        return 0;
    }
    /* Some stacks finish starting elfldr a little after the tile is opened.
     * Retry briefly instead of failing on the first refused connection. */
    int fd = -1;
    for (int i = 0; i < 30 && fd < 0; ++i) {
        fd = connect_local(ELFLDR_PORT);
        if (fd < 0) {
            if (i == 0)
                notify("LUNA KBM VI: aguardando elfldr (9021)...");
            sleep_ms(500);
        }
    }
    if (fd < 0) {
        notify("LUNA KBM VI [LUNA-E02]: elfldr nao responde (9021). Confira kstuff pronto e loader; foto desta mensagem.");
        wait_for_close(NULL);
        return 0;
    }
    set_timeouts(fd, 5);
    int bad = send_all(fd, g_elf, n);
    close(fd);
    if (bad) {
        notify(bad == -2
            ? "LUNA KBM VI [LUNA-E03]: envio ao elfldr travou (timeout). Reboot limpo e foto desta mensagem."
            : "LUNA KBM VI [LUNA-E03]: falha ao enviar ao elfldr. Foto desta mensagem.");
        wait_for_close(NULL);
        return 0;
    }
    notify("LUNA KBM VI: iniciado");
    /* Say so when the payload never comes up (unsupported firmware, crash)
     * instead of leaving a silent black screen. Identity, not just a port. */
    int up = 0, foreign = 0;
    for (int i = 0; i < 40 && !up; ++i) {
        sleep_ms(500);
        int p = probe_bridge();
        if (p == 1) up = 1;
        else if (p < 0) foreign = 1;
    }
    if (!up)
        notify(foreign
            ? "LUNA KBM VI [LUNA-E04]: payload enviado, mas 8099 nao se identificou como LUNA em 20 s. Feche (botao PS), reboot limpo e foto."
            : "LUNA KBM VI [LUNA-E04]: payload enviado, tela nao subiu em 20 s. Feche (botao PS), reboot limpo e foto.");
    wait_for_close(up
        ? "LUNA KBM VI [LUNA-E05]: a LUNA subiu, mas nao fechou esta tela. Feche com o botao PS e abra a LUNA de novo; foto se repetir."
        : NULL);
    return 0;
}
