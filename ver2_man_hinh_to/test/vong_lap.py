# -*- coding: utf-8 -*-
"""Vong lap tu kiem khep kin cho ver2.

Moi vong:
  1. POST /xiaozhi/say  -> server goi LLM + TTS -> thiet bi phat ra loa
  2. mic thu lai chinh tieng loa do (can CONFIG_USE_SERVER_AEC=y -> che do realtime)
  3. thiet bi day tiec thu duoc len server
  4. server chay VAD + Whisper -> ra chu
  5. so chu Whisper doc duoc voi chu server da bao TTS doc

Doc COM song song de biet loa co keu that khong (LOA peak) va mic nghe duoc bao
nhieu (MIC peak/rms). Mo cong KHONG dung DTR/RTS vi lam the la reset ESP32-S3.
"""
import io, json, os, re, subprocess, sys, threading, time, urllib.request
sys.stdout.reconfigure(encoding="utf-8", errors="replace")

PORT  = os.environ.get("XZ_PORT", "COM3")
BASE  = "https://xiaozhi-esp32-server.fly.dev"
TOKEN = os.environ["XZ_CTRL_TOKEN"]
FLY   = os.environ.get("XZ_FLY", r"C:\Users\minhq\.fly\bin\fly.exe")
APP   = "xiaozhi-esp32-server"
SP    = os.path.dirname(os.path.abspath(__file__))

LOI_NHAC = sys.argv[1] if len(sys.argv) > 1 else "Chao Sophia, hom nay troi the nao?"
CHO      = float(os.environ.get("XZ_CHO", "45"))     # giay doc serial sau khi ban
VONG     = os.environ.get("XZ_VONG", "1")

import serial

# ---------------------------------------------------------------- serial
s = serial.Serial()
s.port, s.baudrate, s.timeout = PORT, 115200, 0.2
s.dtr = False          # PHAI dat truoc open()
s.rts = False
s.open()

t0, lines, stop = time.monotonic(), [], threading.Event()

def doc():
    buf = b""
    while not stop.is_set():
        try:
            b = s.read(4096)
        except Exception as e:
            lines.append((time.monotonic() - t0, "[loi doc: %r]" % e)); return
        if not b:
            continue
        buf += b
        while b"\n" in buf:
            one, buf = buf.split(b"\n", 1)
            txt = one.decode("utf-8", "replace").rstrip("\r")
            if txt:
                lines.append((time.monotonic() - t0, txt))

th = threading.Thread(target=doc, daemon=True); th.start()

# ---------------------------------------------------------------- ban cau
print("[vong %s] doc COM %s 3 s roi ban: %r" % (VONG, PORT, LOI_NHAC), flush=True)
time.sleep(3)
moc = time.strftime("%H:%M:%S")
req = urllib.request.Request(
    BASE + "/xiaozhi/say",
    data=json.dumps({"text": LOI_NHAC}).encode("utf-8"),
    headers={"Authorization": "Bearer " + TOKEN, "Content-Type": "application/json",
             "User-Agent": "xiaozhi-diag/1.0"}, method="POST")
t_ban = time.monotonic() - t0
try:
    with urllib.request.urlopen(req, timeout=20) as r:
        print("[vong %s] t=%.1fs POST /say -> HTTP %d" % (VONG, t_ban, r.status), flush=True)
except Exception as e:
    print("[vong %s] t=%.1fs POST /say LOI: %r" % (VONG, t_ban, e), flush=True)
    stop.set(); s.close(); sys.exit(1)

time.sleep(CHO)
stop.set(); th.join(timeout=2); s.close()

tho = os.path.join(SP, "vong%s_tho.txt" % VONG)
with io.open(tho, "w", encoding="utf-8", newline="\n") as f:
    for t, txt in lines:
        f.write("%7.2f  %s\n" % (t, txt))
print("\n[log tho] %s" % tho, flush=True)

# ---------------------------------------------------------------- khoi dong lai?
reset = [(t, txt) for t, txt in lines
         if re.search(r"rst:0x|Brownout|E BOD|unknown -> starting|panic|Guru", txt)]
if reset:
    print("\n!!! THIET BI KHOI DONG LAI GIUA CHUNG !!!", flush=True)
    for t, txt in reset[:8]:
        print("%7.2f  %s" % (t, txt))

# ---------------------------------------------------------------- tom tat thiet bi
print("\n--- THIET BI: trang thai, loa, mic ---", flush=True)
loa, mic_khi_noi, mic_khi_im, dang_noi = [], [], [], False
for t, txt in lines:
    if "State:" in txt or "Incoming JSON" in txt or "abort" in txt.lower():
        print("%7.2f  %s" % (t, txt.split("] ", 1)[-1] if "] " in txt else txt))
    if "-> speaking" in txt: dang_noi = True
    if "speaking ->" in txt: dang_noi = False
    m = re.search(r"LOA peak=(\d+) vol=(\d+)", txt)
    if m: loa.append(int(m.group(1)))
    m = re.search(r"MIC peak=(\d+) rms=(\d+) cat_dinh=(\d+)", txt)
    if m:
        (mic_khi_noi if dang_noi else mic_khi_im).append(
            (int(m.group(1)), int(m.group(2)), int(m.group(3))))

def tom(ten, ds):
    if not ds:
        print("  %-18s (khong co so lieu)" % ten); return
    pk = [a for a, b, c in ds]; rm = [b for a, b, c in ds]; ct = sum(c for a, b, c in ds)
    print("  %-18s n=%-3d peak %d..%d (tb %d)  rms %d..%d (tb %d)  cat_dinh=%d"
          % (ten, len(ds), min(pk), max(pk), sum(pk)//len(pk),
             min(rm), max(rm), sum(rm)//len(rm), ct))

print()
if loa:
    print("  %-18s n=%-3d peak %d..%d" % ("LOA (nguon TTS)", len(loa), min(loa), max(loa)))
else:
    print("  %-18s KHONG CO -> loa khong nhan duoc du lieu" % "LOA (nguon TTS)")
tom("MIC luc loa noi", mic_khi_noi)
tom("MIC luc im", mic_khi_im)

# ---------------------------------------------------------------- log server
print("\n--- SERVER (fly logs) ---", flush=True)
try:
    out = subprocess.run([FLY, "logs", "-a", APP, "--no-tail"],
                         capture_output=True, text=True, timeout=90,
                         encoding="utf-8", errors="replace").stdout
except Exception as e:
    print("  khong lay duoc log: %r" % e); out = ""

sach = [re.sub(r"\x1b\[[0-9;]*m", "", ln) for ln in out.splitlines() if "OTA GET" not in ln]
# Moc = dong server nhan dung cau minh vua go. Lay lan xuat hien CUOI CUNG:
# chay lai cung mot cau thi lan dau la cua vong truoc, bat nham la cham diem sai.
moc_i = max((i for i, ln in enumerate(sach)
             if "go tu may tinh" in ln and LOI_NHAC[:30] in ln), default=None)
if moc_i is None:
    print("  (khong thay luot nao cho cau vua go — server chua nhan duoc?)")
    giu = []
else:
    giu = [ln for ln in sach[moc_i:]
           if re.search(r"listen |VAD:|nghe duoc|tra loi|stt=|bo qua|luot xong"
                        r"|go tu may tinh|loi khi tra loi|task tra loi chet|wake word", ln)]
for ln in giu[-22:]:
    print("  " + (ln.split("]", 1)[-1].strip() if "]" in ln else ln))

# ---------------------------------------------------------------- phan xu
noi_ra  = re.findall(r">> tra loi \[[^\]]*\] '(.+?)'", "\n".join(giu))
nghe_ve = re.findall(r">> stt='(.+?)'", "\n".join(giu))
bo_qua  = re.findall(r"bo qua: khong phai cau noi \('(.+?)'", "\n".join(giu))

import difflib, unicodedata

def chuan(x):
    x = unicodedata.normalize("NFC", x.lower())
    return re.sub(r"[^\w\s]", "", x, flags=re.UNICODE).split()

print("\n===== PHAN XU VONG %s =====" % VONG)
if not loa:
    print("  => HONG: khong co du lieu ra loa (loa chua cam, hoac khong co goi tieng)")
elif len(noi_ra) < 1:
    print("  => HONG: server khong sinh duoc cau tra loi nao")
else:
    # Cau robot noi o luot /say, va cau mic nghe lai o luot ke tiep.
    # stt[0] luon la chinh cau minh go, nen cau nghe lai la stt[1] tro di.
    nghe = nghe_ve[1] if len(nghe_ve) > 1 else None
    goc  = noi_ra[0]
    print("  robot NOI RA :", goc)
    print("  mic NGHE LAI :", nghe if nghe else "(khong co luot nao quay ve)")
    if bo_qua:
        print("  bi loai bo   :", bo_qua[-1])
    if nghe is None:
        if bo_qua:
            print("  => HONG: tieng ve toi Whisper nhung bi loc 'khong phai cau noi'")
        else:
            print("  => HONG: tieng mic khong vuot duoc nguong VAD (xem 'khung tinh la tieng noi')")
    else:
        a, b = chuan(goc), chuan(nghe)
        ti = difflib.SequenceMatcher(None, a, b).ratio()
        print("  do khop tu   : %.0f%% (%d/%d tu)" % (ti * 100,
              sum(1 for x in difflib.SequenceMatcher(None, a, b).get_matching_blocks()
                  for _ in range(x.size)), max(len(a), len(b))))
        if ti >= 0.8:
            print("  => DAT: vong khep kin chay thong, chu ve gan dung nguyen van")
        elif ti >= 0.4:
            print("  => GAN DAT: vong chay nhung chu bi lech nhieu")
        else:
            print("  => HONG: co chu ve nhung khac han cau da noi")
if reset:
    print("  !! kem theo: thiet bi da khoi dong lai giua chung, so lieu tren khong tron ven")
