import json, time, urllib.request, re, sys, glob, os
BASE = "http://localhost:4181"
def send(body):
    req = urllib.request.Request(BASE + "/device/send", data=json.dumps(body).encode(), headers={"Content-Type": "application/json"})
    urllib.request.urlopen(req, timeout=10).read()
def logfile():
    return max(glob.glob("D:/cardputer/.pio/device-logs/*.log"), key=os.path.getmtime)
def scan():
    hb = None; feeds = 0
    with open(logfile(), encoding="utf-8", errors="ignore") as fh:
        for line in fh:
            if "@@HB" in line:
                m = re.search(r"@@HB (\{.*\})", line)
                try:
                    if m: hb = json.loads(m.group(1))
                except Exception: pass
            if "url: /sabemos/feed" in line: feeds += 1
    return hb, feeds
N = int(sys.argv[1])
send({"type": "special", "value": "FN_DEL"}); time.sleep(3)
hb0, f0 = scan()
print(f"inicio: heap={hb0['heap']} maxBlock={hb0['maxBlock']} pedidos_feed={f0}", flush=True)
for i in range(1, N + 1):
    send({"type": "key", "value": "5"}); time.sleep(14)
    send({"type": "special", "value": "FN_DEL"}); time.sleep(3)
    hb, f = scan()
    print(f"ciclo {i:2d}: heap={hb['heap']} maxBlock={hb['maxBlock']} minHeap={hb['minHeap']} pedidos_feed_acumulados={f} ecra={hb['screen']}", flush=True)
