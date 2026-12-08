#!/usr/bin/env python3
"""
Converts the web build of Kizumichi into the data folder the 3DS engine reads.

  python3 tools/build_data.py "<path to web build>" [--out romfs]
                              [--only scenes|images|audio] [--all-audio] [--jobs N]

Needs: Python 3 + Pillow, ffmpeg (with libvorbis) and Node.js (scenes step only).
The output (romfs/) gets embedded into kizumichi.3dsx at build time - nothing to copy to the SD card.
"""
import argparse, json, os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

TOP_W, TOP_H = 400, 240          # top screen
PORTRAIT_MAX_H, PORTRAIT_MAX_W = 240, 256
MUSIC_RATE, MUSIC_Q = 32000, "2"  # lower MUSIC_RATE (e.g. 24000) if audio stutters on an Old 3DS
SFX_RATE, SFX_Q = 22050, "3"
SKIP_SCENES = {"joke", "demochapt"}          # test pages in the web build
ENTRY_POINTS = ["c1", "int1", "c2s1", "int2", "c3", "int3", "c4"]  # chapter select list

def safe(name: str) -> str:
    stem = Path(name).stem if re.search(r"\.[A-Za-z0-9]{2,4}$", name) else name
    s = re.sub(r"[^a-z0-9]+", "_", stem.lower()).strip("_")
    return s or "x"

def sid(file_or_id: str) -> str:
    return safe(re.sub(r"\.html$", "", str(file_or_id)).lower())

def esc(s: str) -> str:
    return str(s).replace("\\", "\\\\").replace("\r", "").replace("\n", "\\n").strip()

def pot(n: int) -> int:
    p = 1
    while p < n: p <<= 1
    return p

# ───────────────────────── scenes ─────────────────────────
def build_scenes(web: Path, out: Path):
    here = Path(__file__).parent
    tmp = Path(tempfile.mkdtemp()) / "data.json"
    subprocess.run(["node", str(here / "extract_game_data.js"), str(web), str(tmp)], check=True)
    data = json.loads(tmp.read_text(encoding="utf-8"))
    scenes, encs, codex = data["scenes"], data["encounters"], data["codex"]
    scn_dir, enc_dir = out / "scn", out / "enc"
    scn_dir.mkdir(parents=True, exist_ok=True); enc_dir.mkdir(parents=True, exist_ok=True)
    used = {"bg": set(), "music": set(), "sfx": set(), "chr": set()}

    def resolve_next(nf):
        """-> (battle_id or None, next_scene_id or None)"""
        if not nf: return None, None
        n = sid(nf)
        if n in encs:
            return n, resolve_next(encs[n].get("nextPage"))[1]
        if n in sid_set and n not in SKIP_SCENES: return None, n
        return None, None   # launcher / unknown = end of the playable build

    sid_set = {sid(k) for k in scenes}
    ids = {}
    for fid, cfg in scenes.items():
        if fid in SKIP_SCENES: continue
        ids[fid] = sid(fid)
    for fid, cfg in scenes.items():
        if fid in SKIP_SCENES: continue
        battle, nxt = resolve_next(cfg.get("nextFile"))
        if fid == "int1":            # web launcher hands Act I -> Act II via the practice battle
            battle, nxt = "prac_encount", "c2s1"
        L = [f"title {esc(cfg.get('chapter', fid))}"]
        if nxt: L.append(f"next {nxt}")
        if battle: L.append(f"battle {battle}")
        for s in cfg["scenes"]:
            L.append("=")
            bg = s.get("bg")
            if bg: L.append(f"bg {'none' if bg in ('none', 'blank') else safe(bg)}"); 
            if bg and bg not in ("none", "blank"): used["bg"].add(bg)
            if s.get("music"):
                m = s["music"]; L.append(f"music {'none' if m == 'none' else safe(m)}")
                if m != "none": used["music"].add(m)
            if s.get("sfx") and s["sfx"] != "none":
                L.append(f"sfx {safe(s['sfx'])}"); used["sfx"].add(s["sfx"])
            if s.get("location"): L.append(f"loc {esc(s['location'])}")
            if s.get("character"): L.append(f"who {esc(s['character'])}")
            for i, k in enumerate(("portrait1", "portrait2", "portrait3")):
                v = s.get(k) or (s.get("portrait") if i == 0 else "") or (s.get("standingPortrait") if i == 0 else "")
                if v: L.append(f"p{i+1} {safe(v)}"); used["chr"].add(v)
            for k in s.get("introduces", []): L.append(f"intro {k}")
            if s.get("bgSkipFade"): L.append("skipfade 1")
            if s.get("gwCinematic"): L.append("big 1")
            seq = s.get("bgSequence", [])
            if isinstance(seq, (dict, str)): seq = [seq]
            for st in seq:
                if isinstance(st, str): st = {"bg": st}
                bgn = st.get("bg")
                flags = ",".join(k for k in ("zoomGlide", "slideUp", "skipFade", "fadeToBlack", "fadeToWhite", "wipeDown", "zoomThrough", "ghostZoom") if st.get(k)) or "-"
                hold = st.get("holdMs", st.get("peakHoldMs", st.get("fadeMs", 0)))
                L.append(f"seq {safe(bgn) if bgn else '-'} {flags} {int(hold)}")
                if bgn: used["bg"].add(bgn)
            L.append(f"text {esc(s.get('text', ''))}")
        (scn_dir / f"{ids[fid]}.scn").write_text("\n".join(L) + "\n", encoding="utf-8")

    for eid, e in encs.items():
        K = [("name", e.get("name", "")), ("subtitle", e.get("subtitle", "")), ("location", e.get("location", "")),
             ("bg", e.get("bg", "")), ("bgm", e.get("bgm", "")), ("enemies", ",".join(e.get("enemies", []))),
             ("boss", int(bool(e.get("isBoss")))), ("party", e.get("party", "")), ("intro", e.get("introLog", "")),
             ("gimmick", e.get("gimmick") or "")]
        (enc_dir / f"{eid}.kv").write_text("\n".join(f"{k} {esc(v)}" for k, v in K) + "\n", encoding="utf-8")

    (scn_dir / "_index.txt").write_text("\n".join(
        f"{sid(i)}\t{esc(scenes[i]['chapter'])}" for i in ENTRY_POINTS if i in scenes) + "\n", encoding="utf-8")
    codex_lines = []
    for k, c in codex.items():
        codex_lines.append("\t".join([k, esc(c["name"]), esc(c["role"]), safe(c["portrait"]), esc(c["bio"])]))
        used["chr"].add(c["portrait"])
    (out / "codex.txt").write_text("\n".join(codex_lines) + "\n", encoding="utf-8")
    used["music"].add("Onward.mp3"); used["sfx"].add("start-game.wav")
    (out / "_used_assets.json").write_text(json.dumps({k: sorted(v) for k, v in used.items()}, indent=1))
    print(f"scenes: {len(ids)} files, encounters: {len(encs)}, codex: {len(codex)}")
    return {k: sorted(v) for k, v in used.items()}

# ───────────────────────── images ─────────────────────────
def write_kimg(im, path: Path):
    from PIL import Image
    im = im.convert("RGBA")
    w, h = im.size
    tw, th = pot(w), pot(h)
    if tw > 1024 or th > 1024: raise ValueError(f"{path.name}: {w}x{h} too large for a 3DS texture")
    canvas = Image.new("RGBA", (tw, th), (0, 0, 0, 0)); canvas.paste(im, (0, 0))
    r, g, b, a = canvas.split()
    raw = Image.merge("RGBA", (a, b, g, r)).tobytes()          # bytes A,B,G,R == GPU RGBA8 layout
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "wb") as f:
        f.write(b"KIMG" + w.to_bytes(2, "little") + h.to_bytes(2, "little") + tw.to_bytes(2, "little") + th.to_bytes(2, "little"))
        f.write(raw)

def find_ci(folder: Path, name: str):
    p = folder / name
    if p.exists(): return p
    low = name.lower()
    for c in folder.iterdir():
        if c.name.lower() == low: return c
    return None

def build_images(web: Path, out: Path, used):
    from PIL import Image
    media, chars = web / "FC-MEDIA", web / "FC-CHAR"
    n = 0
    for name in used["bg"]:
        src = find_ci(media, name)
        if not src: print("  ! missing background:", name); continue
        dst = out / "bg" / f"{safe(name)}.kimg"
        im = Image.open(src).convert("RGB")
        s = max(TOP_W / im.width, TOP_H / im.height)               # "cover": fill the top screen, crop the overflow
        im = im.resize((max(TOP_W, round(im.width * s)), max(TOP_H, round(im.height * s))), Image.LANCZOS)
        l, t = (im.width - TOP_W) // 2, (im.height - TOP_H) // 2
        write_kimg(im.crop((l, t, l + TOP_W, t + TOP_H)), dst); n += 1
    for name in used["chr"]:
        src = find_ci(chars, name)
        if not src: print("  ! missing portrait:", name); continue
        im = Image.open(src).convert("RGBA")
        s = min(PORTRAIT_MAX_H / im.height, PORTRAIT_MAX_W / im.width, 1.0)
        im = im.resize((max(1, round(im.width * s)), max(1, round(im.height * s))), Image.LANCZOS)
        write_kimg(im, out / "chr" / f"{safe(name)}.kimg"); n += 1
    logo = find_ci(web, "logo.png")
    if logo:
        im = Image.open(logo).convert("RGBA"); s = min(380 / im.width, 215 / im.height)
        write_kimg(im.resize((round(im.width * s), round(im.height * s)), Image.LANCZOS), out / "ui" / "logo.kimg"); n += 1
    print(f"images: {n} converted")

# ───────────────────────── audio ─────────────────────────
def ffmpeg_ogg(src: Path, dst: Path, rate: int, ch: int, q: str):
    dst.parent.mkdir(parents=True, exist_ok=True)
    if dst.exists() and dst.stat().st_mtime >= src.stat().st_mtime: return "skip"
    r = subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", str(src), "-vn", "-ac", str(ch), "-ar", str(rate),
                        "-c:a", "libvorbis", "-q:a", q, str(dst)], capture_output=True, text=True)
    return "ok" if r.returncode == 0 else f"FAIL {r.stderr.strip()[:200]}"

def build_audio(web: Path, out: Path, used, all_audio: bool, jobs: int):
    ost, media = web / "FC-OST", web / "FC-MEDIA"
    todo = []
    def pick(folder, name):
        p = find_ci(folder, name) or find_ci(media, name) or find_ci(ost, name)
        return p
    if all_audio:
        for f in sorted(ost.iterdir()):
            if f.suffix.lower() in (".mp3", ".wav", ".ogg"): todo.append((f, out / "bgm" / f"{safe(f.name)}.ogg", MUSIC_RATE, 2, MUSIC_Q))
        for f in sorted(media.iterdir()):
            if f.suffix.lower() in (".mp3", ".wav"): todo.append((f, out / "sfx" / f"{safe(f.name)}.ogg", SFX_RATE, 1, SFX_Q))
    else:
        for name in used["music"]:
            p = pick(ost, name)
            if p: todo.append((p, out / "bgm" / f"{safe(name)}.ogg", MUSIC_RATE, 2, MUSIC_Q))
            else: print("  ! missing music:", name)
        for name in used["sfx"]:
            p = pick(media, name)
            if p: todo.append((p, out / "sfx" / f"{safe(name)}.ogg", SFX_RATE, 1, SFX_Q))
            else: print("  ! missing sfx:", name)
    with ThreadPoolExecutor(max_workers=jobs) as ex:
        results = list(ex.map(lambda t: (t[0].name, ffmpeg_ogg(*t)), todo))
    bad = [r for r in results if r[1].startswith("FAIL")]
    for n, r in bad: print("  !", n, r)
    print(f"audio: {len(results) - len(bad)}/{len(results)} ok")

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("web_build"); ap.add_argument("--out", default=str(Path(__file__).parent.parent / "romfs"))
    ap.add_argument("--only", choices=["scenes", "images", "audio"]); ap.add_argument("--all-audio", action="store_true")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    a = ap.parse_args()
    web, out = Path(a.web_build), Path(a.out)
    if not (web / "js" / "engine.js").exists(): sys.exit(f"{web} doesn't look like the Kizumichi web build (no js/engine.js)")
    out.mkdir(parents=True, exist_ok=True)
    used = None
    if a.only in (None, "scenes") or not (out / "_used_assets.json").exists():
        used = build_scenes(web, out)
    else:
        used = json.loads((out / "_used_assets.json").read_text())
    if a.only in (None, "images"): build_images(web, out, used)
    if a.only in (None, "audio"): build_audio(web, out, used, a.all_audio, a.jobs)
    tot = sum(f.stat().st_size for f in out.rglob("*") if f.is_file())
    print(f"done -> {out}  ({tot/1e6:.1f} MB)")

if __name__ == "__main__":
    main()
