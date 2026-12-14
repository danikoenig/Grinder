# Komposition Grinder-1.2-Reel (Call & Response): 1080x1920, 30 fps
# Aufruf (im Ordner mit out/ von tests/ReelRender12.cpp): python3 compose12.py   ->  grinder_call_response.mp4
#                                                         python3 compose12.py preview 3.5 20  ->  Standbilder
import json, subprocess, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import numpy as np

W, H, FPS = 1080, 1920, 30
D = json.load(open("out/events.json"))
BAR = D["bar"]; TOTAL = D["total"]; GUI_UNTIL = D["guiUntil"]
R0 = D["rects"]
FONT = "/usr/share/fonts/opentype/inter/"
def font(w, s): return ImageFont.truetype(FONT + {"black": "Inter-Black.otf", "bold": "Inter-Bold.otf", "med": "Inter-Medium.otf", "semi": "Inter-SemiBold.otf"}[w], s)

BG1, BG2 = (23, 24, 28), (15, 16, 19)
TEXT, DIM = (236, 238, 242), (125, 130, 140)
SLOT = [(255, 122, 47), (77, 208, 225), (179, 136, 255), (255, 213, 79)]   # Pitch, Oktave, Slide, Accent
CALL, RESP = SLOT[0], SLOT[2]
URL = "danikoenig.github.io/plugins"

def union(*rs):
    x0 = min(r[0] for r in rs); y0 = min(r[1] for r in rs)
    x1 = max(r[0] + r[2] for r in rs); y1 = max(r[1] + r[3] for r in rs)
    return [x0, y0, x1 - x0, y1 - y0]
def pad(r, p): return [r[0] - p, r[1] - p, r[2] + 2 * p, r[3] + 2 * p]

cr, st, pv = R0["cr"], R0["steps"], R0["preview"]
FOCUS = {
    "full":   [0, 0, 1200, 750],
    "steps":  [st[0] - 6, st[1] - 6, 610, st[3] + 12],            # Steps 1-8
    "crlive": [430, cr[1] - 8, 500, 410],                          # Tension, NEW, LIVE, RESP, Vorschau
    "crmode": [140, cr[1] - 8, 520, 410],                          # MODE-Schalter
    "crprev": [560, cr[1] - 8, 520, 410],                          # Vorschau Call / Response
    "tiles":  [pv[0] - 14, cr[1] - 8, cr[0] + cr[2] + 8 - (pv[0] - 14), 410],
}

K = BAR
# start, ende, titel, untertitel, fokus, farbe  (fokus "arr" = Arrangement-Grafik statt GUI)
SCENES = [
    (0.0, 1.5 * K, "", "", "full", CALL),
    (1.5 * K, 5.3 * K, "THE CALL", "your sequence  ·  A minor  ·  synth 1", "steps", CALL),
    (5.3 * K, 9.8 * K, "CALL & RESPONSE", "LIVE on: synth 2 answers", "crlive", RESP),
    (9.8 * K, 13.2 * K, "IT ANSWERS IN KEY", "same scale  ·  resolves to the root", "crprev", RESP),
    (13.2 * K, 17.2 * K, "MIRROR", "the melody upside down", "crmode", RESP),
    (17.2 * K, 20.1 * K, "REVERSE", "the call played backwards", "crmode", RESP),
    (20.1 * K, 24.3 * K, "MORE TENSION", "more changes  ·  more tension notes", "crlive", SLOT[3]),
    (24.3 * K, 26.1 * K, "NEW", "roll another answer", "crlive", SLOT[3]),
    (26.1 * K, 28.6 * K, "DRAG IT OUT", "CALL + RESPONSE as MIDI files", "tiles", SLOT[1]),
    (28.6 * K, GUI_UNTIL, "TWO SYNTHS TAKE TURNS", "drop both on the same bar", "arr", SLOT[1]),
]

def scene_at(t):
    for i, s in enumerate(SCENES):
        if s[0] <= t < s[1]: return i
    return len(SCENES) - 1

def ease(x): x = max(0.0, min(1.0, x)); return x * x * (3 - 2 * x)

BOX_W, BOX_TOP, BOX_MAXH = 1020, 600, 1080
def focus_of(i): return FOCUS.get(SCENES[i][4], FOCUS["full"])

def crop_at(t):
    i = scene_at(t)
    cur = focus_of(i)
    if i == 0 or SCENES[i - 1][4] == "arr": return cur
    prev = focus_of(i - 1)
    u = ease((t - SCENES[i][0]) / 0.5)
    return [prev[k] + (cur[k] - prev[k]) * u for k in range(4)]

def box_for(crop):
    s = BOX_W / crop[2]
    h = crop[3] * s
    if h > BOX_MAXH:
        s = BOX_MAXH / crop[3]; h = BOX_MAXH
    w = crop[2] * s
    x = (W - w) / 2
    y = BOX_TOP + (BOX_MAXH - h) * 0.3
    return x, y, w, h, s

# --- statischer Hintergrund
def make_bg():
    g = np.linspace(0, 1, H)[:, None, None]
    bg = (np.array(BG1) * (1 - g) + np.array(BG2) * g) * np.ones((1, W, 1))
    glow = Image.new("RGB", (W // 4, H // 4), (0, 0, 0))
    gd = ImageDraw.Draw(glow)
    for (cx, cy), c in zip([(0, 0), (W, 0), (0, H), (W, H)], SLOT):
        gd.ellipse([(cx - 520) / 4, (cy - 520) / 4, (cx + 520) / 4, (cy + 520) / 4], fill=tuple(int(v * 0.16) for v in c))
    glow = glow.filter(ImageFilter.GaussianBlur(40)).resize((W, H), Image.BILINEAR)
    return Image.fromarray(np.clip(bg + np.asarray(glow, dtype=np.float32), 0, 255).astype(np.uint8))
BG = make_bg()

def logo(d, x, y, q, gap):
    bw = q * 0.26
    for s, hh in enumerate([0.55, 1.0, 0.4, 0.75]):
        xx = x + s * (bw + gap)
        d.rounded_rectangle([xx, y + q * (1 - hh), xx + bw, y + q], radius=bw * 0.3, fill=SLOT[s])

def centered(d, y, text, f, fill):
    w = d.textlength(text, font=f)
    d.text(((W - w) / 2, y), text, font=f, fill=fill)

# --- Cursor
CUR = D["cursor"]
def cursor_at(t):
    if not CUR or t < CUR[0][0]: return None
    for k in range(1, len(CUR)):
        if t <= CUR[k][0]:
            a, b = CUR[k - 1], CUR[k]
            u = ease((t - a[0]) / max(1e-6, b[0] - a[0]))
            return (a[1] + (b[1] - a[1]) * u, a[2] + (b[2] - a[2]) * u, (bool(a[3]) and bool(b[3])) or (bool(a[3]) and t < b[0]))
    last = CUR[-1]
    return (last[1], last[2], bool(last[3]))
press_times = [CUR[k][0] for k in range(1, len(CUR)) if CUR[k][3] and not CUR[k - 1][3]]

def draw_cursor(img, x, y, pressed, t):
    d = ImageDraw.Draw(img, "RGBA")
    for pt in press_times:
        if 0 <= t - pt < 0.35:
            r = 14 + (t - pt) * 150; a = int(200 * (1 - (t - pt) / 0.35))
            d.ellipse([x - r, y - r, x + r, y + r], outline=(255, 255, 255, a), width=4)
    if pressed:
        d.ellipse([x - 20, y - 20, x + 20, y + 20], fill=(255, 255, 255, 60))
    s = 1.9
    pts = [(0, 0), (0, 22), (5.5, 17), (9.5, 26), (13, 24.5), (9, 16), (16, 16)]
    poly = [(x + px * s, y + py * s) for px, py in pts]
    d.polygon([(px + 2, py + 3) for px, py in poly], fill=(0, 0, 0, 110))
    d.polygon(poly, fill=(255, 255, 255, 255), outline=(20, 20, 24, 255))
    d.line(poly + [poly[0]], fill=(20, 20, 24, 255), width=3)

# Datei-Chip, der beim Rausziehen am Cursor haengt
DRAGS = [(26.3 * K, 26.3 * K + 1.3, "Grinder Call A2 2 bars.mid", CALL),
         (27.4 * K, 27.4 * K + 1.3, "Grinder Response Answer A2 2 bars.mid", RESP)]
def draw_chip(d, x, y, label, col, a):
    f = font("bold", 26)
    tw = d.textlength(label, font=f)
    if x + 34 + tw + 70 > W - 24:      # am rechten Rand: Schild links vom Cursor
        x = max(-34 + 24, x - tw - 70 - 60)
    d.rounded_rectangle([x + 34, y + 30, x + 34 + tw + 70, y + 84], radius=14, fill=(29, 31, 36, int(235 * a)), outline=col + (int(255 * a),), width=3)
    for i, yy in enumerate([14, 8, 11, 5]):
        d.rounded_rectangle([x + 50 + i * 8, y + 30 + yy + 14, x + 55 + i * 8, y + 30 + yy + 19], radius=2, fill=col + (int(255 * a),))
    d.text((x + 94, y + 43), label, font=f, fill=TEXT + (int(255 * a),))

# --- Arrangement-Grafik (zwei Spuren, Clips wechseln sich ab, Abspielkopf synchron zum Ton)
CALL_P = [0, 7, 12, 10, 7, None, 3, 5, 7, 3, 0, None, -2, 0, 3, 7]
RESP_P = [7, 10, 15, 14, 10, None, 7, 8, 10, 7, 3, None, 2, 3, 7, 12]
def draw_arr(img, t, alpha):
    x0, y0, w, h = 60, 640, W - 120, 900
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    d.rounded_rectangle([x0, y0, x0 + w, y0 + h], radius=26, fill=(25, 27, 31, 255), outline=(60, 63, 72, 255), width=2)
    head = 170; lanes_y = y0 + 110
    bars = 8
    gx0, gx1 = x0 + head + 20, x0 + w - 30
    bw = (gx1 - gx0) / bars
    fl = font("semi", 26)
    for b in range(bars + 1):
        xx = gx0 + b * bw
        d.line([(xx, y0 + 60), (xx, y0 + h - 40)], fill=(45, 48, 56, 255), width=2)
        if b < bars: d.text((xx + 8, y0 + 64), str(b + 1), font=fl, fill=DIM)
    lane_h = 330
    for li, (name, sub, col, pitches, off) in enumerate([("SYNTH 1", "CALL", CALL, CALL_P, 0), ("SYNTH 2", "RESPONSE", RESP, RESP_P, 2)]):
        ly = lanes_y + li * (lane_h + 30)
        d.text((x0 + 26, ly + lane_h / 2 - 40), name, font=font("black", 30), fill=TEXT)
        d.text((x0 + 26, ly + lane_h / 2 + 2), sub, font=font("bold", 22), fill=col)
        for start in range(off, bars, 4):
            cx0, cx1 = gx0 + start * bw + 3, gx0 + (start + 2) * bw - 3
            d.rounded_rectangle([cx0, ly, cx1, ly + lane_h], radius=12, fill=tuple(int(v * 0.28) for v in col) + (255,), outline=col + (255,), width=3)
            d.rectangle([cx0 + 2, ly + 2, cx1 - 2, ly + 34], fill=col + (255,))
            d.text((cx0 + 12, ly + 4), sub, font=font("bold", 20), fill=(20, 20, 24))
            nw = (cx1 - cx0) / 16
            for k, pch in enumerate(pitches):
                if pch is None: continue
                ny = ly + lane_h - 26 - (pch + 4) / 22 * (lane_h - 80)
                d.rounded_rectangle([cx0 + k * nw + 3, ny, cx0 + (k + 0.62) * nw + 3, ny + 12], radius=3, fill=col + (255,))
    # Abspielkopf: Arrangement-Takt 1 = Reel-Takt 28
    pb = (t / BAR) - 28.0
    if 0 <= pb <= bars:
        px = gx0 + pb * bw
        d.line([(px, y0 + 56), (px, y0 + h - 40)], fill=(255, 255, 255, 230), width=4)
        d.polygon([(px - 12, y0 + 50), (px + 12, y0 + 50), (px, y0 + 66)], fill=(255, 255, 255, 230))
    if alpha < 1.0:
        layer.putalpha(layer.getchannel("A").point(lambda v: int(v * alpha)))
    img.paste(layer, (0, 0), layer)

def gui_frame(f):
    return Image.open(f"out/frames/{f:04d}.jpg").convert("RGB")

F_CAP_T, F_CAP_S = font("black", 92), font("med", 40)
F_TITLE, F_TSUB = font("black", 122), font("semi", 44)
F_SMALL = font("semi", 34)

shadow_cache = {}
def shadow(bx, by, bw, bh):
    key = (int(bx), int(by), int(bw), int(bh))
    if key not in shadow_cache:
        if len(shadow_cache) > 64: shadow_cache.clear()
        sh = Image.new("RGBA", (W // 2, H // 2), (0, 0, 0, 0))
        ImageDraw.Draw(sh).rounded_rectangle([(bx + 6) / 2, (by + 18) / 2, (bx + bw + 6) / 2, (by + bh + 24) / 2], radius=13, fill=(0, 0, 0, 150))
        shadow_cache[key] = sh.filter(ImageFilter.GaussianBlur(11)).resize((W, H), Image.BILINEAR)
    return shadow_cache[key]

def render(f):
    t = f / FPS
    img = BG.copy()
    d = ImageDraw.Draw(img, "RGBA")
    i = scene_at(t)
    sc = SCENES[i]

    if t < GUI_UNTIL + 0.6:
        if sc[4] == "arr":
            draw_arr(img, t, ease((t - sc[0]) / 0.45))
        else:
            gf = gui_frame(min(f, int(GUI_UNTIL * FPS) - 1))
            crop = crop_at(t)
            bx, by, bw, bh, s = box_for(crop)
            region = gf.crop((int(crop[0]), int(crop[1]), int(crop[0] + crop[2]), int(crop[1] + crop[3]))).resize((int(bw), int(bh)), Image.LANCZOS)
            if i == 0:
                region = Image.blend(region, Image.new("RGB", region.size, BG2), 0.55)
            shd = shadow(bx, by, bw, bh)
            img.paste(shd, (0, 0), shd)
            mask = Image.new("L", region.size, 0)
            ImageDraw.Draw(mask).rounded_rectangle([0, 0, region.size[0] - 1, region.size[1] - 1], radius=22, fill=255)
            img.paste(region, (int(bx), int(by)), mask)
            d = ImageDraw.Draw(img, "RGBA")
            d.rounded_rectangle([bx, by, bx + bw, by + bh], radius=22, outline=(255, 255, 255, 30), width=2)
            c = cursor_at(t)
            if c and i > 0:
                cx = bx + (c[0] - crop[0]) * s; cy = by + (c[1] - crop[1]) * s
                if by - 40 < cy < by + bh + 60:
                    for (a0, a1, label, col) in DRAGS:
                        if a0 + 0.15 <= t <= a1 + 0.2:
                            draw_chip(ImageDraw.Draw(img, "RGBA"), cx, cy, label, col, ease((t - a0 - 0.15) / 0.2) * (1 - ease((t - a1) / 0.2)))
                    draw_cursor(img, cx, cy, c[2], t)

        d = ImageDraw.Draw(img, "RGBA")
        if i == 0:
            u = ease(t / 0.5)
            logo(d, W / 2 - 62, 230 - 30 * (1 - u), 130, 12)
            centered(d, 395, "GRINDER 1.2", F_TITLE, TEXT)
            centered(d, 545, "new: call & response", F_TSUB, RESP)
        else:
            u = ease((t - sc[0]) / 0.35)
            a = int(255 * u)
            yoff = 26 * (1 - u)
            d.rounded_rectangle([W / 2 - 40, 300 + yoff, W / 2 + 40, 308 + yoff], radius=4, fill=sc[5] + (a,))
            tw = d.textlength(sc[2], font=F_CAP_T)
            fcap = F_CAP_T if tw < W - 80 else font("black", int(92 * (W - 80) / tw))
            centered(d, 335 + yoff, sc[2], fcap, TEXT + (a,))
            centered(d, 455 + yoff, sc[3], F_CAP_S, DIM + (a,))
            logo(d, 72, 108, 48, 5)
            d.text((158, 112), "GRINDER", font=font("black", 40), fill=TEXT)
            d.text((158 + d.textlength("GRINDER ", font=font("black", 40)), 112), "1.2", font=font("black", 40), fill=RESP)
        centered(d, 1790, "free  ·  MIDI sequencer  ·  VST3 + AU + CLAP  ·  Mac", F_SMALL, DIM)

    # Endkarte
    if t >= GUI_UNTIL:
        u = ease((t - GUI_UNTIL) / 0.6)
        end = BG.copy()
        e = ImageDraw.Draw(end, "RGBA")
        logo(e, W / 2 - 86, 400, 180, 16)
        centered(e, 630, "GRINDER 1.2", font("black", 112), TEXT)
        centered(e, 775, "16-step sequencer", F_TSUB, DIM)
        lines = [("call & response in the same scale", RESP), ("mirror  ·  reverse  ·  answer  ·  vary", TEXT), ("drag the sequence out as MIDI", TEXT)]
        for k, (ln, col) in enumerate(lines):
            centered(e, 900 + k * 62, ln, font("semi", 40), col)
        centered(e, 1140, "MIDI FX  +  Instrument  ·  Bitwig  ·  Logic  ·  Ableton", font("bold", 34), SLOT[1])
        fu = font("bold", 40)
        tw = e.textlength(URL, font=fu)
        bx0 = (W - tw) / 2 - 40
        e.rounded_rectangle([bx0, 1250, W - bx0, 1352], radius=24, fill=(29, 31, 36, 255), outline=SLOT[0] + (255,), width=3)
        centered(e, 1277, URL, fu, TEXT)
        centered(e, 1392, "free download  ·  link in description", font("med", 36), DIM)
        centered(e, 1700, "by Dani Koenig", font("semi", 36), DIM)
        img = Image.blend(img, end, u) if u < 1 else end
    return img

if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "preview":
        for ts in sys.argv[2:]:
            render(int(float(ts) * FPS)).save(f"/tmp/prev_{float(ts):05.2f}.jpg", quality=88)
        sys.exit(0)
    n = int(round(TOTAL * FPS))
    p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS),
                          "-i", "-", "-c:v", "libx264", "-preset", "veryfast", "-crf", "18", "-pix_fmt", "yuv420p", "video_tmp.mp4"],
                         stdin=subprocess.PIPE)
    for f in range(n):
        p.stdin.write(render(f).tobytes())
        if f % 300 == 0: print("compose", f, "/", n, flush=True)
    p.stdin.close(); p.wait()
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", "video_tmp.mp4", "-i", "out/audio.wav", "-c:v", "copy",
                    "-af", "alimiter=limit=0.89:level=0", "-c:a", "aac", "-b:a", "256k", "-shortest", "-movflags", "+faststart",
                    "grinder_call_response.mp4"], check=True)
    print("video done")
