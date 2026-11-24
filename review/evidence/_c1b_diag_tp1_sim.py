# _c1b_diag_tp1_sim.py — DIAG-TP1 offline replica (card t_68fd1945, read-only)
# Faithful model of the b1489c6 paint path:
#   SpectralEngine::updateBands -> publishUiTaps (triple buffer, SPECTRALENGINE.H:482-495)
#   EQDisplay gather -> uiSlotAcquire / paintRowTapsStale / guard rebuild /
#   RowCurve move (EQDISPLAY.CPP:501-563)
#   evalBandResponseDbTaps (SPECTRALENGINE.H:283-302: N==0 -> EXACTLY 0.0)
# Battery constants (tests/display_truth_probe.cpp battery16):
#   W=860 fs=48000 melody 110/164.8/220/130.81/98 noteDur=1.2s block=512
#   measure at 0.48s into note; gain=+6 q=1 asym=1 track=1 gate=Always dyn=0
# Battery ground truth (_c1b_r18_battery_run1.txt lines 6-14):
#   notes 1-3: painted flat 0.00 dB (peak 20.33Hz @ x=2), engine real (eng 1.000)
#   notes 4-5: painted == engine (maxdiff 0.0202 / 0.0483 dB)  [GREEN - preserve]
import cmath, math

NFFT, KHOP, NB = 1024, 480, 512
KUI = 3

# ---- shared model (SpectralEngine.h:124-184, 256-265, 283-302) ----
def build_band_spectrum(f0, asym, gain_db, q, fs, H=None):
    K = 512
    f0c = min(max(f0, 20.0), fs * 0.499)
    a = min(max(asym, 0.25), 4.0)
    G = 10.0 ** (gain_db / 20.0)
    raw_sigma = fs * min(max(q, 0.05), 36.0) / (2.0 * math.pi * f0c)
    sigma = min(max(raw_sigma, 6.0), 160.0)
    lam, sigma_one = 0.0, 0.0
    if raw_sigma > 160.0:
        r = min((raw_sigma - 160.0) / 200.0, 1.0)
        lam = r * r * (3.0 - 2.0 * r)
        sigma_one = min(raw_sigma, 160.0)
    bell = [0.0] * K
    ssum = 0.0
    for n in range(K):
        x = float(n) - 256.0
        s = sigma / a if x >= 0.0 else sigma * a
        w = 0.5 + 0.5 * math.cos(math.pi * x / 256.0)
        val = math.exp(-0.5 * (x / s) * (x / s)) * math.cos(2.0 * math.pi * f0c * x / fs) * w
        if lam > 0.0:
            one = math.exp(-x / sigma_one) * math.cos(2.0 * math.pi * f0c * x / fs) * w if x >= 0.0 else 0.0
            val = (1.0 - lam) * val + lam * one
        bell[n] = val
        ssum += val
    mean = ssum / K
    B = [0j] * NFFT
    for n in range(K):
        B[n] = complex(bell[n] - mean, 0.0)
    B = fft_inplace(B, False)
    k0 = min(max(int(f0c * NFFT / fs + 0.5), 1), NFFT // 2)
    bmag = abs(B[k0])
    if lam <= 0.0:
        t = (G - 1.0) / bmag if bmag > 1e-12 else 0.0
    else:
        ang0 = -2.0 * math.pi * 256.0 * k0 / NFFT
        B0 = B[k0]
        c = math.cos(ang0) * B0.real + math.sin(ang0) * B0.imag
        bb = bmag * bmag
        t = (-c + math.sqrt(c * c + bb * (G * G - 1.0))) / bb if bb > 1e-18 else 0.0
    H = [0j] * NFFT
    for k in range(NFFT):
        ang = -2.0 * math.pi * 256.0 * k / NFFT
        H[k] = complex(math.cos(ang), math.sin(ang)) + t * B[k]
    return H

def fft_inplace(h, inverse):
    n = len(h)
    levels = int(math.log2(n))
    bits = [0] * n
    for i in range(1, n):
        bits[i] = (bits[i >> 1] << levels >> (levels - 1)) + bits[i >> 1]
        # standard bit-reversal
    rev = [0] * n
    for i in range(1, n):
        j = (bits[i] + (bits[i >> 1] >> 1)) if False else _bitrev(i, levels)
        rev[i] = j
    for i in range(n):
        if i < rev[i]:
            h[i], h[rev[i]] = h[rev[i]], h[i]
    ln = 2
    while ln <= n:
        ang = (2.0 * math.pi / ln) * (-1.0 if not inverse else 1.0)
        step = cmath.exp(1j * ang)
        i = 0
        while i < n:
            w = 1 + 0j
            j = 0
            while j < ln // 2:
                u = h[i + j]
                v = h[i + j + ln // 2] * w
                h[i + j] = u + v
                h[i + j + ln // 2] = u - v
                w *= step
                j += 1
            i += ln
        ln <<= 1
    if inverse:
        inv_n = 1.0 / n
        for i in range(n):
            h[i] *= inv_n
    return h

def _bitrev(i, levels):
    r = 0
    for b in range(levels):
        r = (r << 1) | ((i >> b) & 1)
    return r

def kernel_taps_from_spectrum(H):
    h = list(H)
    N = len(h)
    if N == 0:
        return h
    return fft_inplace(h, True)

def eval_band_response_db_taps(h, f, fs, e):
    N = len(h)
    if N == 0:
        return 0.0  # SPECTRALENGINE.H:286 — EXACT flat-0.0000 signature
    w = -2.0 * math.pi * f / fs
    wp = cmath.exp(1j * w)
    ph = 1 + 0j
    acc = 0j
    for n in range(N):
        acc += h[n] * ph
        ph *= wp
        if (n & 255) == 255:
            m = abs(ph)
            if m > 0.0:
                ph /= m
    a = 2.0 * math.pi * f * (N // 4) / fs
    r = acc * cmath.exp(1j * a)
    ec = min(max(e, 0.0), 1.0)
    return 20.0 * math.log10(abs((1.0 - ec) + ec * r) + 1e-300)

def tracking_row_taps_at_anchor(freq, asym, gain_db, q, fs):
    H = build_band_spectrum(freq, asym, gain_db, q, fs)
    return kernel_taps_from_spectrum(H)

# ---- engine replica: hop retune + triple-buffer publish (SPECTRALENGINE.H:456-520) ----
class Engine:
    def __init__(self, fs):
        self.fs = fs
        self.kernelF0 = 0.0
        self.tracked = 0.0
        self.taps = []
        self.seq = 0
        self.buffers = [[] for _ in range(KUI)]  # UiTapsSlot buffers: taps + kernelF0
        self.buffersF0 = [0.0] * KUI
        self.appliedEng = 0.0
        self.engLerp = 1.0 - math.exp(-(KHOP / fs) / 0.008)
        # True  = shipped acquire src=(s-1u)%3 (SpectralEngine.h:503/:520)
        #         -> reader names the buffer last written by publish S-1: ONE retune
        #         behind the newest, and after the first publish it names a
        #         never-written buffer (empty).
        # False = proposed fix acquire src=s%3 (read the newest publish).
        self.reader_lagged = True

    def publish(self):
        s = self.seq
        dst = (s + 1) % KUI
        self.buffers[dst] = list(self.taps)
        self.buffersF0[dst] = self.kernelF0
        self.seq = s + 1

    def retune_publish(self, kf):
        H = build_band_spectrum(kf, 1.0, 6.0, 1.0, self.fs)
        self.taps = kernel_taps_from_spectrum(H)
        self.kernelF0 = kf
        self.publish()

    def update_bands(self, pitch):
        if pitch > 0.0:
            self.tracked = pitch
        kf = self.tracked if self.tracked > 0.0 else 110.0
        if self.kernelF0 <= 0.0 or abs(math.log2(kf / self.kernelF0)) > 0.004:
            self.retune_publish(kf)
        self.appliedEng = 1.0  # gate Always, dyn 0 -> target 1.0 (slewed)

    def acquire(self):
        s = self.seq
        if s == 0:
            return None, 0.0  # UiTapsSlot out default (taps empty, kernelF0Hz 0)
        src = (s - 1) % KUI if self.reader_lagged else s % KUI
        return self.buffers[src], self.buffersF0[src]

    def taps_ref(self):
        s = self.seq
        if s == 0:
            return []  # kEmpty
        src = (s - 1) % KUI if self.reader_lagged else s % KUI
        return self.buffers[src]

    def response_db(self, f, e):
        return eval_band_response_db_taps(self.taps, f, self.fs, e)

# ---- paint replica (EQDISPLAY.CPP:492-577) ----
def paint_scan(engine, measured_track, fs, w=860, move_bug=True):
    slotF0 = engine.acquire()[1]
    row_bp_freq = slotF0 if slotF0 > 0.0 else measured_track
    rowF0 = slotF0
    stale = not (measured_track > 0.0 and rowF0 > 0.0 and abs(math.log2(rowF0 / measured_track)) <= 0.05)
    owned = None
    taps_ref = None if stale else engine.taps_ref()
    if taps_ref is None or len(taps_ref) == 0:
        owned = tracking_row_taps_at_anchor(
            row_bp_freq if slotF0 <= 0.0 else slotF0, 1.0, 6.0, 1.0, fs)
        taps_ref = owned
    # EQDISPLAY.CPP:563  curves.push_back(std::move(c))
    # std::move TRANSFERS c.owned's buffer and leaves c.owned EMPTY; tapsRef (a raw
    # pointer copied by value) then names the moved-from vector -> size 0 at scan time.
    # Fresh rows point into the engine slot buffer and survive the move.
    if move_bug and owned is not None:
        taps_ref = []  # moved-from c.owned (size()==0) as the scan observes it
    ys = []
    for x in range(0, w + 1):
        f = 20.0 * (24000.0 / 20.0) ** (x / w)
        ys.append(eval_band_response_db_taps(taps_ref, f, fs, 1.0))
    return ys

def scenario(fs, reader_lagged, move_bug, extra_retune_45, label):
    # Full battery timeline: 112 blocks per note, measurement at block 44 (0.479 s),
    # then the note tail continues (the probe keeps processing after measuring).
    melody = [110.0, 164.8, 220.0, 130.81, 98.0]
    note_dur, block = 1.2, 512
    eng = Engine(fs)
    eng.reader_lagged = reader_lagged
    n = 0
    out = []
    for note, f in enumerate(melody):
        block_ns = int(note_dur * fs / block)   # 112
        settle = block_ns * 2 // 5              # 44 blocks ~ 0.479 s == probe settleBlocks
        jitter = 0
        for b in range(block_ns):
            t = (n + b * block) / fs
            ni = min(int(t / note_dur), 4)
            eng.update_bands(melody[ni])
            if extra_retune_45 and note >= 3:
                # Battery-implied in-note publishes. PitchTracker physics (documented
                # in the verdict: relock snap |log2|>0.5, untrusted-frame decay *0.92,
                # 0.06 s smoothing lerp over 0.09 s frames) means a note transition
                # often fires SEVERAL retunes (decay + snap/lerp steps) and post-snap
                # interpolation wobble >0.4% fires more. One extra +0.5% retune here
                # models that cadence so the lagged reader can land on fresh data.
                dt = t - note * note_dur
                if jitter == 0 and 0.14 < dt < 0.17:
                    eng.retune_publish(eng.kernelF0 * 1.005)
                    jitter = 1
            if b == settle - 1:                 # measurement point, mid-note
                ys = paint_scan(eng, melody[ni], fs, move_bug=move_bug)
                eng_db = [eval_band_response_db_taps(eng.taps,
                          20.0 * (24000.0 / 20.0) ** (x / 860.0), fs, 1.0) for x in range(2, 858)]
                maxpar = max(abs(ys[x] - eng_db[x - 2]) for x in range(2, 858))
                ex = max(range(856), key=lambda i: eng_db[i])
                bx = max(range(2, 858), key=lambda x: ys[x])
                out.append((note + 1, bx, ys[bx], ex + 2, eng_db[ex], maxpar, eng.seq))
        n += block_ns * block
    print(f"== {label} ==")
    for (nt, bx, bdb, ex, edb, maxpar, seq) in out:
        print(f"note {nt}: painted peak x={bx} ({bdb:+.4f} dB) | engine peak x={ex} "
              f"({edb:+.4f} dB) | maxdiff {maxpar:.4f} dB | peak off {abs(bx-ex)} px | seq={seq}")
    print()

def main():
    fs = 48000.0
    a = kernel_taps_from_spectrum(build_band_spectrum(130.81, 1.0, 6.0, 1.0, fs))
    b = kernel_taps_from_spectrum(build_band_spectrum(130.81 * 1.005, 1.0, 6.0, 1.0, fs))
    def db(h, x):
        return eval_band_response_db_taps(h, 20.0 * (24000.0 / 20.0) ** (x / 860.0), fs, 1.0)
    md = max(abs(db(a, x) - db(b, x)) for x in range(2, 858))
    da = max(db(a, x) for x in range(2, 858)); db_ = max(db(b, x) for x in range(2, 858))
    pa = max(range(2, 858), key=lambda x: db(a, x)); pb = max(range(2, 858), key=lambda x: db(b, x))
    print(f"fingerprint: painted taps = ONE publish behind engine taps_ (anchors +0.5%): "
          f"row maxdiff {md:.4f} dB, peak-dB off {abs(da-db_):.4f}, peak px off {abs(pa-pb)}")
    print("(battery notes 4-5 residuals: maxdiff 0.0202/0.0483 dB, peak-dB off 0.0013/0.0047)")
    print()
    scenario(fs, True, True, False,
             "V0 CURRENT b1489c6 (acquire (s-1)%3 + line-563 move-alias); 1 retune/publish per note")
    scenario(fs, True, True, True,
             "V1 = V0 + battery-implied extra in-note publish notes 4-5 (YIN decay/snap/wobble cadence)")
    scenario(fs, False, True, False,
             "V2 PRIMARY FIX: acquire src = s%3 (read newest publish); move-alias left in place")
    scenario(fs, True, False, False,
             "V3 alias fixed only; lagged acquire left in place")
    scenario(fs, False, False, False,
             "V4 both fixed (reference)")
    print("battery ground truth (r18): notes1-3 painted flat 0.00 @20.33Hz x=2, off 219/225/227 px,")
    print("maxdiff 6.6245/7.3553/8.0953; notes4-5 maxdiff 0.0202/0.0483 (GREEN)")

main()
