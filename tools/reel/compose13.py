# Komposition Grinder-1.3-Reel (LINK, zwei 303): 1080x1920, 30 fps
# Aufruf (im Ordner mit out/ von tests/ReelRender13.cpp): python3 compose13.py   ->  grinder_1.3_link.mp4
#                                                         python3 compose13.py preview 3.5 20  ->  Standbilder
import json, subprocess, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import numpy as np

W, H, FPS = 1080, 1920, 30
D = json.load(open("out/events.json"))
BAR = D["bar"]; TOTAL = D["total"]; GUI_UNTIL = D["guiUntil"]; LINK_AT = D["linkAt"]
R0 = D["rects"]
FONT = "/usr/share/fonts/opentype/inter/"
def font(w, s): return ImageFont.truetype(FONT + {"black": "Inter-Black.otf", "bold": "Inter-Bold.otf", "med": "Inter-Medium.otf", "semi": "Inter-SemiBold.otf"}[w], s)

BG1, BG2 = (23, 24, 28), (15, 16, 19)
TEXT, DIM = (236, 238, 242), (125, 130, 140)
SLOT = [(255, 122, 47), (77, 208, 225), (179, 136, 255), (255, 213, 79)]
CALL, RESP = SLOT[0], SLOT[2]
URL = "danikoenig.github.io/plugins"

cr, st, lk, outc = R0["cr"], R0["steps"], R0["link"], R0["output"]
FOCUS = {
    "full":   [0, 0, 1200, 750],
    "steps":  [st[0] - 6, st[1] - 6, 610, st[3] + 12],
    "output": [outc[0] - 8, outc[1] - 8, outc[2] + 16, outc[3] + 16],
    "crlink": [lk[0] + lk[2] / 2 - 250, cr[1] - 8, 500, 430],
    "crmode": [140, cr[1] - 8, 520, 410],
    "crtens": [380, cr[1] - 8, 520, 410],
    "split":  [8, cr[1] - 8, 760, 380],
}

K = BAR
# start, ende, titel, untertitel, fokus, farbe, quelle ("A" = Grinder 1, "B" = Grinder 2, "AB" = beide)
SCENES = [
    (0.0, 1.5 * K, "", "", "full", CALL, "A"),
    (1.5 * K, 5.0 * K, "THE CALL", "an acid line  ·  synth 1", "steps", CALL, "A"),
    (5.0 * K, 7.1 * K, "ACCENT", "velocity 70 → 127  ·  you hear it now", "steps", SLOT[3], "A"),
    (7.1 * K, 8.6 * K, "ACC CC", "accent also opens the filter (CC 74)", "output", SLOT[3], "A"),
    (8.6 * K, 12.4 * K, "LINK A SECOND GRINDER", "on synth 2  ·  one click", "crlink", RESP, "B"),
    (12.4 * K, 18.4 * K, "CALL & RESPONSE", "synth 1 calls  ·  synth 2 answers", "split", RESP, "AB"),
    (18.4 * K, 22.4 * K, "MIRROR", "the answer upside down", "crmode", RESP, "A"),
    (22.4 * K, 26.4 * K, "MORE TENSION", "the answer gets wilder", "crtens", SLOT[3], "A"),
    (26.4 * K, GUI_UNTIL, "TWO 303s  ·  ONE SEQUENCE", "no routing  ·  works in any DAW", "split", SLOT[1], "AB"),
]

def scene_at(t):
    for i, s in enumerate(SCENES):
        if s[0] <= t < s[1]: return i
    return len(SCENES) - 1

def ease(x): x = max(0.0, min(1.0, x)); return x * x * (3 - 2 * x)

BOX_W, BOX_TOP, BOX_MAXH = 1020, 600, 1080

def crop_at(t):
    i = scene_at(t)
    cur = FOCUS[SCENES[i][4]]
    if i == 0 or SCENES[i - 1][6] != SCENES[i][6] or SCENES[i][4] == "split" or SCENES[i - 1][4] == "split":
        return cur
    prev = FOCUS[SCENES[i - 1][4]]
    u = ease((t - SCENES[i][0]) / 0.5)
    return [prev[k] + (cur[k] - prev[k]) * u for k in range(4)]

def box_for(crop, maxh=BOX_MAXH, top=BOX_TOP):
    s = BOX_W / crop[2]
    h = crop[3] * s
    if h > maxh:
        s = maxh / crop[3]; h = maxh
    w = crop[2] * s
    return (W - w) / 2, top + (maxh - h) * 0.3, w, h, s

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

# --- Cursor (5. Feld: 0 = Grinder 1, 1 = Grinder 2)
CUR = D["cursor"]
def cursor_at(t):
    if not CUR or t < CUR[0][0]: return None
    for k in range(1, len(CUR)):
        if t <= CUR[k][0]:
            a, b = CUR[k - 1], CUR[k]
            u = ease((t - a[0]) / max(1e-6, b[0] - a[0]))
            return (a[1] + (b[1] - a[1]) * u, a[2] + (b[2] - a[2]) * u,
                    (bool(a[3]) and bool(b[3])) or (bool(a[3]) and t < b[0]), int(b[4]))
    last = CUR[-1]
    return (last[1], last[2], bool(last[3]), int(last[4]))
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

def gui_frame(src, f):
    f = min(f, int(GUI_UNTIL * FPS) - 1)
    return Image.open(f"out/frames{src}/{f:04d}.jpg").convert("RGB")

shadow_cache = {}
def shadow(bx, by, bw, bh):
    key = (int(bx), int(by), int(bw), int(bh))
    if key not in shadow_cache:
        if len(shadow_cache) > 64: shadow_cache.clear()
        sh = Image.new("RGBA", (W // 2, H // 2), (0, 0, 0, 0))
        ImageDraw.Draw(sh).rounded_rectangle([(bx + 6) / 2, (by + 18) / 2, (bx + bw + 6) / 2, (by + bh + 24) / 2], radius=13, fill=(0, 0, 0, 150))
        shadow_cache[key] = sh.filter(ImageFilter.GaussianBlur(11)).resize((W, H), Image.BILINEAR)
    return shadow_cache[key]

def place(img, gf, crop, bx, by, bw, bh, dim=0.0, outline=None):
    region = gf.crop((int(crop[0]), int(crop[1]), int(crop[0] + crop[2]), int(crop[1] + crop[3]))).resize((int(bw), int(bh)), Image.LANCZOS)
    if dim > 0:
        region = Image.blend(region, Image.new("RGB", region.size, BG2), dim)
    shd = shadow(bx, by, bw, bh)
    img.paste(shd, (0, 0), shd)
    mask = Image.new("L", region.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, region.size[0] - 1, region.size[1] - 1], radius=22, fill=255)
    img.paste(region, (int(bx), int(by)), mask)
    d = ImageDraw.Draw(img, "RGBA")
    if outline:
        d.rounded_rectangle([bx - 3, by - 3, bx + bw + 3, by + bh + 3], radius=24, outline=outline, width=6)
    else:
        d.rounded_rectangle([bx, by, bx + bw, by + bh], radius=22, outline=(255, 255, 255, 30), width=2)

def phase_at(t):
    # 0 = Call (Synth 1), 1 = Antwort (Synth 2); vor dem ersten Antwort-Takt nach LINK immer Call
    b = int(t / BAR + 1e-6)
    if t < LINK_AT or b < 11: return 0
    return b % 2

F_CAP_T, F_CAP_S = font("black", 92), font("med", 40)
F_TITLE, F_TSUB = font("black", 122), font("semi", 44)
F_SMALL = font("semi", 34)

def render(f):
    t = f / FPS
    img = BG.copy()
    i = scene_at(t)
    sc = SCENES[i]

    if t < GUI_UNTIL + 0.6:
        c = cursor_at(t)
        if sc[6] == "AB":
            crop = FOCUS["split"]
            bx, by, bw, bh, s = box_for(crop, maxh=500, top=600)
            ph = phase_at(t)
            for k, (src, label, col, y0) in enumerate([("A", "SYNTH 1  ·  CALL", CALL, 600), ("B", "SYNTH 2  ·  RESPONSE", RESP, 600 + bh + 110)]):
                active = ph == k
                place(img, gui_frame(src, f), crop, bx, y0, bw, bh, dim=0.0 if active else 0.45,
                      outline=col + (255,) if active else None)
                d = ImageDraw.Draw(img, "RGBA")
                fl = font("black", 34)
                tw = d.textlength(label, font=fl)
                d.rounded_rectangle([bx, y0 - 62, bx + tw + 40, y0 - 12], radius=14, fill=col + ((255,) if active else (90,)))
                d.text((bx + 20, y0 - 56), label, font=fl, fill=(20, 20, 24) if active else TEXT)
        else:
            crop = crop_at(t)
            bx, by, bw, bh, s = box_for(crop)
            place(img, gui_frame(sc[6], f), crop, bx, by, bw, bh, dim=0.55 if i == 0 else 0.0)
            if c and i > 0 and (c[3] == (0 if sc[6] == "A" else 1)):
                cx = bx + (c[0] - crop[0]) * s; cy = by + (c[1] - crop[1]) * s
                if by - 40 < cy < by + bh + 60 and bx - 40 < cx < bx + bw + 40:
                    draw_cursor(img, cx, cy, c[2], t)
            # Grinder-Nummer am Ausschnitt
            d = ImageDraw.Draw(img, "RGBA")
            if i > 0:
                tag = "GRINDER 1  ·  SYNTH 1" if sc[6] == "A" else "GRINDER 2  ·  SYNTH 2"
                col = CALL if sc[6] == "A" else RESP
                fl = font("bold", 28)
                tw = d.textlength(tag, font=fl)
                d.rounded_rectangle([bx, by - 56, bx + tw + 36, by - 12], radius=12, fill=col + (255,))
                d.text((bx + 18, by - 51), tag, font=fl, fill=(20, 20, 24))

        d = ImageDraw.Draw(img, "RGBA")
        if i == 0:
            u = ease(t / 0.5)
            logo(d, W / 2 - 62, 230 - 30 * (1 - u), 130, 12)
            centered(d, 395, "GRINDER 1.3", F_TITLE, TEXT)
            centered(d, 545, "call & response  ·  now with LINK", F_TSUB, RESP)
        else:
            u = ease((t - sc[0]) / 0.35)
            a = int(255 * u)
            yoff = 26 * (1 - u)
            top = 300 if sc[6] != "AB" else 250
            d.rounded_rectangle([W / 2 - 40, top + yoff, W / 2 + 40, top + 8 + yoff], radius=4, fill=sc[5] + (a,))
            tw = d.textlength(sc[2], font=F_CAP_T)
            fcap = F_CAP_T if tw < W - 80 else font("black", int(92 * (W - 80) / tw))
            centered(d, top + 35 + yoff, sc[2], fcap, TEXT + (a,))
            centered(d, top + 155 + yoff, sc[3], F_CAP_S, DIM + (a,))
            logo(d, 72, 108, 48, 5)
            d.text((158, 112), "GRINDER", font=font("black", 40), fill=TEXT)
            d.text((158 + d.textlength("GRINDER ", font=font("black", 40)), 112), "1.3", font=font("black", 40), fill=RESP)
        centered(d, 1810, "free  ·  MIDI sequencer  ·  VST3 + AU + CLAP  ·  Mac", F_SMALL, DIM)

    if t >= GUI_UNTIL:
        u = ease((t - GUI_UNTIL) / 0.6)
        end = BG.copy()
        e = ImageDraw.Draw(end, "RGBA")
        logo(e, W / 2 - 86, 380, 180, 16)
        centered(e, 610, "GRINDER 1.3", font("black", 112), TEXT)
        centered(e, 755, "16-step sequencer", F_TSUB, DIM)
        lines = [("LINK: a second Grinder answers", RESP), ("call & response in the same scale", TEXT),
                 ("stronger accent  ·  ACC CC to the filter", TEXT), ("drag call & response out as MIDI", TEXT)]
        for k, (ln, col) in enumerate(lines):
            centered(e, 880 + k * 62, ln, font("semi", 40), col)
        centered(e, 1160, "MIDI FX  +  Instrument  ·  Bitwig  ·  Logic  ·  Ableton", font("bold", 34), SLOT[1])
        fu = font("bold", 40)
        tw = e.textlength(URL, font=fu)
        bx0 = (W - tw) / 2 - 40
        e.rounded_rectangle([bx0, 1260, W - bx0, 1362], radius=24, fill=(29, 31, 36, 255), outline=SLOT[0] + (255,), width=3)
        centered(e, 1287, URL, fu, TEXT)
        centered(e, 1402, "free download  ·  link in description", font("med", 36), DIM)
        centered(e, 1700, "by Dani Koenig", font("semi", 36), DIM)
        img = Image.blend(img, end, u) if u < 1 else end
    return img

if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "preview":
        for ts in sys.argv[2:]:
            render(int(float(ts) * FPS)).save(f"/tmp/p13_{float(ts):05.2f}.jpg", quality=88)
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
                    "grinder_1.3_link.mp4"], check=True)
    print("video done")
