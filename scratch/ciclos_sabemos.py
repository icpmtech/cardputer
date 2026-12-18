import json, time, urllib.request, re, sys, glob, os
BASE = "http://localhost:4181"
def send(body):
    req = urllib.request.Request(BASE + "/device/send", data=json.dumps(body).encode(), headers={"Content-Type": "application/json"})
    urllib.request.urlopen(req, timeout=10).read()
def last_hb():
    f = max(glob.glob("D:/cardputer/.pio/device-logs/*.log"), key=os.path.getmtime)
    hb = None
    with open(f, encoding="utf-8", errors="ignore") as fh:
        for line in fh:
            if "@@HB" in line:
                m = re.search(r"@@HB (\{.*\})", line)
                if m: hb = json.loads(m.group(1))
    return hb
N = int(sys.argv[1]) if len(sys.argv) > 1 else 20
send({"type": "special", "value": "FN_DEL"}); time.sleep(3)
rows = []
for i in range(1, N + 1):
    send({"type": "key", "value": "5"}); time.sleep(3)
    send({"type": "key", "value": "r"}); time.sleep(15)
    send({"type": "special", "value": "FN_DEL"}); time.sleep(4)
    hb = last_hb()
    rows.append((i, hb["heap"], hb["maxBlock"], hb["minHeap"], hb["screen"]))
    print(f"ciclo {i:2d}: heap={hb['heap']} maxBlock={hb['maxBlock']} minHeap={hb['minHeap']} ecra={hb['screen']}", flush=True)
