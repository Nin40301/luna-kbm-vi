#!/usr/bin/env python3
"""Isolated reviewer repros against the host build (real kbm_http+kbm_api,
fake bridge) on localhost only. Started by run_repros.sh; expects the
server on 127.0.0.1:18099 with token 'host-test-token' and a GTA VI title
(so the profile has layers). Asserts CURRENT behaviour; fixes flip these.
No PS5, no LAN: loopback only."""
import json, socket, sys, time, urllib.request, urllib.error

BASE = "http://127.0.0.1:18099"

def get(path, headers=None):
    req = urllib.request.Request(BASE + path, headers=headers or {})
    try:
        with urllib.request.urlopen(req, timeout=5) as r:
            return r.status, dict(r.headers), r.read()
    except urllib.error.HTTPError as e:
        return e.code, dict(e.headers), e.read()

def raw(data: bytes, read_timeout=5.0):
    s = socket.create_connection(("127.0.0.1", 18099), timeout=5)
    s.sendall(data)
    s.settimeout(read_timeout)
    out = b""
    try:
        while True:
            chunk = s.recv(65536)
            if not chunk:
                break
            out += chunk
    except socket.timeout:
        pass
    s.close()
    return out

def main():
    # H1: mutating endpoints need NO token (only /api/test_command does)
    for path in ["/api/global?lan_input=1", "/api/autostart?on=1",
                 "/api/retake", "/api/activate", "/api/pause?on=1",
                 "/api/global?ds_auto_off=1&game_hooks=0"]:
        st, _, body = get(path)
        assert st == 200 and json.loads(body)["ok"], (path, st, body)
    print("H1 unauthenticated mutations (lan_input/autostart/retake/activate/pause/global): REPRODUCED")

    # H2: sensitive reads need no token; CORS * on everything
    for path in ["/api/state", "/api/test_state", "/api/diag", "/gearscan?do=start", "/gearscan.bin"]:
        st, h, body = get(path)
        assert st == 200, (path, st)
        if path != "/gearscan.bin":  # custom header block, no CORS there
            assert h.get("Access-Control-Allow-Origin") == "*", (path, h)
    print("H2 unauthenticated state/test_state/diag/gearscan + CORS *: REPRODUCED")

    # H3: no Host validation (DNS-rebinding shape) + GET mutation w/ foreign Origin
    st, _, body = get("/api/global?lan_input=0",
                      headers={"Host": "evil.example", "Origin": "https://evil.example"})
    assert st == 200 and json.loads(body)["ok"], (st, body)
    print("H3 foreign Host/Origin accepted for GET mutation: REPRODUCED")

    # H4: test_command IS token-gated, but failure is 400 (not 401/403)
    st, _, body = get("/api/test_command?action=reset")
    assert st == 400 and not json.loads(body)["ok"], (st, body)
    st, _, body = get("/api/test_command?action=reset&token=host-test-token")
    assert st == 200 and json.loads(body)["ok"], (st, body)
    print("H4 test_command token gate works, wrong status class (400): CONFIRMED")

    # H5: duplicate Content-Length: last wins; junk suffix accepted by strtol
    body = b'{"id":"x","actions":[]}'
    req = (b"POST /api/import HTTP/1.0\r\nContent-Length: 99999\r\n"
           b"Content-Length: " + str(len(body)).encode() + b"junk\r\n\r\n" + body)
    out = raw(req)
    assert b" 200 " in out.split(b"\r\n")[0] or b" 400 " in out.split(b"\r\n")[0], out[:200]
    assert b"413" not in out.split(b"\r\n")[0], out[:200]  # first CL ignored
    print("H5 duplicate/junk Content-Length tolerated (last wins): REPRODUCED", out.split(b"\r\n")[0])

    # H6: no HTTP version / request-line validation beyond two tokens
    out = raw(b"GET /api/state GARBAGE\r\n\r\n")
    assert out.startswith(b"HTTP/1.0 200"), out[:120]
    print("H6 bogus HTTP version accepted: REPRODUCED")

    # H7: slowloris: one dripping client blocks the single server thread;
    # a second well-formed request waits for the 2 s recv timeout (or more
    # if bytes keep arriving <2 s apart).
    s = socket.create_connection(("127.0.0.1", 18099), timeout=5)
    s.sendall(b"GET /api/state HTTP/1.0\r\nX-Drip: ")
    t0 = time.time()
    st, _, _ = get("/api/state")   # queued behind the drip connection
    dt = time.time() - t0
    s.close()
    assert st == 200 and dt >= 1.5, (st, dt)
    print(f"H7 single-thread head-of-line blocking: second request waited {dt:.1f}s: REPRODUCED")

    # H8: /api/layer shift UB probe is run separately under UBSan
    # (see run_repros.sh); here just confirm the endpoint is unauthenticated.
    st, _, body = get("/api/layer?l=1")
    print("H8 /api/layer unauthenticated, l=1 ->", st, body[:80])

    # cleanup state the repros flipped (still unauthenticated, by design today)
    get("/api/global?lan_input=0&ds_auto_off=0&game_hooks=1")
    get("/api/autostart?on=0")
    get("/gearscan?do=stop")
    print("PASS repro_http (current behaviour documented)")

if __name__ == "__main__":
    main()
