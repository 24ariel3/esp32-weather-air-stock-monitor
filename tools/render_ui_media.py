"""Build and run the host offscreen LVGL 9 simulator and render 480x640 PNGs/GIFs.

Usage:
    python tools/render_ui_media.py
"""
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
SIM_DIR = ROOT / "tools/ui_sim"
LVGL_DIR = ROOT / "firmware/managed_components/lvgl__lvgl"
UI_DIR = ROOT / "firmware/main/ui"
BUILD_DIR = ROOT / "firmware/build/ui-simulator"
OBJ_DIR = BUILD_DIR / "obj"
RAW_DIR = BUILD_DIR / "raw"
OUT_DIR = ROOT / "media"

W, H = 240, 320
SCALE = 2
OUT_W, OUT_H = W * SCALE, H * SCALE
FRAME_BYTES = W * H * 3

INCLUDES = [
    SIM_DIR,
    LVGL_DIR,
    UI_DIR,
    ROOT / "firmware/main",
    ROOT / "firmware/components/battery/include",
    ROOT / "firmware/components/bsec_bme680/include",
    ROOT / "firmware/components/display/include",
    ROOT / "firmware/components/stock_monitor/include",
    ROOT / "firmware/components/time_manager/include",
    ROOT / "firmware/components/weather/include",
    ROOT / "firmware/components/wifi_connect/include",
    SIM_DIR / "idf_stubs",
]

SNIPS = [
    "screen1_dashboard",
    "screen1_expanded",
    "screen2_network",
    "screen2_stocks",
    "screen2_weather",
    "screen2_settings",
]

GIF_SCENARIOS = [
    ("hero", "hero_overview"),
    ("wifi", "feature_wifi_setup"),
    ("stock", "feature_stock_change"),
    ("weather", "feature_weather_city"),
    ("settings", "feature_settings"),
]


def newest_header_mtime() -> float:
    watch_dirs = [
        SIM_DIR,
        ROOT / "firmware/main",
        ROOT / "firmware/components",
    ]
    newest = 0.0
    for d in watch_dirs:
        for p in d.rglob("*.h"):
            newest = max(newest, p.stat().st_mtime)
    return newest


def collect_sources():
    lvgl_srcs = sorted((LVGL_DIR / "src").rglob("*.c"))
    ui_srcs = sorted(UI_DIR.rglob("*.c"))
    app_srcs = [
        ROOT / "firmware/main/ui_updater.c",
        SIM_DIR / "sim_mocks.c",
        SIM_DIR / "sim_main.c",
    ]
    return lvgl_srcs, ui_srcs, app_srcs


def compile_one(gcc: str, src: Path, obj: Path, extra_flags: list[str], hdr_mtime: float) -> Path:
    obj.parent.mkdir(parents=True, exist_ok=True)
    src_mtime = src.stat().st_mtime
    if obj.exists() and obj.stat().st_mtime >= max(src_mtime, hdr_mtime):
        return obj
    cmd = [
        gcc,
        "-O2",
        "-std=gnu11",
        "-DLV_CONF_INCLUDE_SIMPLE",
        "-DLV_KCONFIG_IGNORE",
        *[f"-I{inc}" for inc in INCLUDES],
        *extra_flags,
        "-c",
        str(src),
        "-o",
        str(obj),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"Compile failed for {src}:\n{res.stderr}")
    return obj


def build_simulator() -> Path:
    gcc = shutil.which("gcc")
    if not gcc:
        raise RuntimeError("MinGW gcc not found on PATH")
    if not LVGL_DIR.exists():
        raise RuntimeError(f"LVGL directory missing: {LVGL_DIR}")

    OBJ_DIR.mkdir(parents=True, exist_ok=True)
    hdr_mtime = newest_header_mtime()
    lvgl_srcs, ui_srcs, app_srcs = collect_sources()

    tasks = []
    for src in lvgl_srcs:
        rel = src.relative_to(LVGL_DIR)
        obj = OBJ_DIR / "lvgl" / rel.with_suffix(".o")
        tasks.append((src, obj, ["-w"]))
    for src in ui_srcs:
        rel = src.relative_to(UI_DIR)
        obj = OBJ_DIR / "ui" / rel.with_suffix(".o")
        tasks.append((src, obj, ["-Wno-unused-parameter", "-Wno-unused-function"]))
    for src in app_srcs:
        obj = OBJ_DIR / "app" / (src.stem + ".o")
        flags = ["-Wall", "-Wextra", "-Werror"] if src.parent == SIM_DIR else ["-Wall", "-Wextra"]
        tasks.append((src, obj, flags))

    objs = []
    workers = min(16, (os.cpu_count() or 4) * 2)
    with ThreadPoolExecutor(max_workers=workers) as pool:
        futs = [pool.submit(compile_one, gcc, s, o, f, hdr_mtime) for s, o, f in tasks]
        for fut in futs:
            objs.append(fut.result())

    exe = BUILD_DIR / "sim_runner.exe"
    newest_obj = max(o.stat().st_mtime for o in objs)
    if not exe.exists() or exe.stat().st_mtime < newest_obj:
        # Use response file so command line stays short on Windows
        rsp = BUILD_DIR / "objs.rsp"
        rsp.write_text("\n".join(str(o).replace("\\", "/") for o in objs), encoding="utf-8")
        subprocess.run([gcc, f"@{rsp}", "-lm", "-o", str(exe)], check=True)
    return exe


def draw_touch_overlay(base_img: Image.Image, touch: dict | None) -> Image.Image:
    if not touch:
        return base_img
    ss = 4
    ov = Image.new("RGBA", (OUT_W * ss, OUT_H * ss), (0, 0, 0, 0))
    draw = ImageDraw.Draw(ov)

    cx = (touch["x"] * SCALE + 1) * ss
    cy = (touch["y"] * SCALE + 1) * ss
    alpha = max(0.0, min(1.0, float(touch["alpha"])))
    scale = float(touch.get("scale", 1.0))
    kind = touch.get("kind", "tap")

    a_fill = int(round(85 * alpha))
    a_ring = int(round(220 * alpha))
    a_edge = int(round(145 * alpha))
    a_dot = int(round(220 * alpha))

    if kind == "hold":
        r_outer = int(round(15 * scale * ss))
        r_inner = int(round(6 * ss))
        hold_p = max(0.0, min(1.0, float(touch.get("hold_p", 1.0))))
        # Subtle dark outer halo + translucent sky-blue fill + progress arc
        draw.ellipse((cx - r_outer, cy - r_outer, cx + r_outer, cy + r_outer),
                     fill=(56, 189, 248, a_fill), outline=(15, 23, 42, a_edge), width=3 * ss)
        draw.arc((cx - r_outer + ss, cy - r_outer + ss, cx + r_outer - ss, cy + r_outer - ss),
                 start=-90, end=-90 + int(360 * hold_p),
                 fill=(255, 255, 255, a_ring), width=3 * ss)
        draw.ellipse((cx - r_inner, cy - r_inner, cx + r_inner, cy + r_inner),
                     fill=(255, 255, 255, a_dot), outline=(15, 23, 42, a_edge), width=2 * ss)
    else:
        r_outer = int(round(13 * scale * ss))
        r_inner = int(round(5 * ss))
        draw.ellipse((cx - r_outer, cy - r_outer, cx + r_outer, cy + r_outer),
                     fill=(56, 189, 248, a_fill), outline=(15, 23, 42, a_edge), width=2 * ss)
        draw.ellipse((cx - r_outer + ss, cy - r_outer + ss, cx + r_outer - ss, cy + r_outer - ss),
                     outline=(255, 255, 255, a_ring), width=2 * ss)
        draw.ellipse((cx - r_inner, cy - r_inner, cx + r_inner, cy + r_inner),
                     fill=(255, 255, 255, a_dot), outline=(15, 23, 42, a_edge), width=1 * ss)

    ov_small = ov.resize((OUT_W, OUT_H), Image.Resampling.LANCZOS)
    return Image.alpha_composite(base_img.convert("RGBA"), ov_small).convert("RGB")


def raw_to_upscaled(raw_bytes: bytes) -> Image.Image:
    im = Image.frombytes("RGB", (W, H), raw_bytes)
    return im.resize((OUT_W, OUT_H), Image.Resampling.NEAREST)


def build_shared_palette(frames: list[Image.Image]) -> Image.Image:
    # Build a crisp 256-color global palette from representative frames across the clip
    step = max(1, len(frames) // 16)
    samples = frames[::step][:16]
    sheet = Image.new("RGB", (OUT_W, OUT_H * len(samples)))
    for i, fr in enumerate(samples):
        sheet.paste(fr, (0, i * OUT_H))
    return sheet.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)


def encode_gif(name: str, raw_path: Path, tl_path: Path, out_gif: Path) -> tuple[int, int]:
    meta = json.loads(tl_path.read_text(encoding="utf-8"))
    raw = raw_path.read_bytes()
    frame_entries = meta["frames"]
    assert len(raw) == len(frame_entries) * FRAME_BYTES, f"{name}: frame size mismatch"

    rgb_frames: list[Image.Image] = []
    durations: list[int] = []
    for idx, entry in enumerate(frame_entries):
        chunk = raw[idx * FRAME_BYTES : (idx + 1) * FRAME_BYTES]
        img = raw_to_upscaled(chunk)
        img = draw_touch_overlay(img, entry.get("touch"))
        dt = max(30, int(entry["dt_ms"]))
        rgb_frames.append(img)
        durations.append(dt)

    pal = build_shared_palette(rgb_frames)
    q_frames = [fr.quantize(palette=pal, dither=Image.Dither.NONE) for fr in rgb_frames]

    q_frames[0].save(
        out_gif,
        save_all=True,
        append_images=q_frames[1:],
        duration=durations,
        loop=0,
        optimize=True,
        disposal=2,
    )
    total_ms = sum(durations)
    return len(q_frames), total_ms


def main() -> None:
    if RAW_DIR.exists():
        shutil.rmtree(RAW_DIR)
    RAW_DIR.mkdir(parents=True, exist_ok=True)
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    exe = build_simulator()
    print(f"Built simulator: {exe.relative_to(ROOT)}")

    # 1. Static snips
    subprocess.run([str(exe), "snips", str(RAW_DIR)], check=True)
    for snip in SNIPS:
        raw = (RAW_DIR / f"{snip}.rgb24").read_bytes()
        assert len(raw) == FRAME_BYTES, f"{snip}: unexpected byte count"
        out_png = OUT_DIR / f"{snip}.png"
        raw_to_upscaled(raw).save(out_png, format="PNG", optimize=True)
        with Image.open(out_png) as check_im:
            assert check_im.size == (OUT_W, OUT_H)
        print(f"Wrote {out_png.relative_to(ROOT)} ({out_png.stat().st_size // 1024} KiB)")

    # 2. Animated GIFs
    for scenario, out_stem in GIF_SCENARIOS:
        subprocess.run([str(exe), scenario, str(RAW_DIR)], check=True)
        out_gif = OUT_DIR / f"{out_stem}.gif"
        n_frames, total_ms = encode_gif(
            out_stem,
            RAW_DIR / f"{out_stem}.rgb24",
            RAW_DIR / f"{out_stem}.json",
            out_gif,
        )
        with Image.open(out_gif) as check_gif:
            assert check_gif.size == (OUT_W, OUT_H)
            n = getattr(check_gif, "n_frames", 1)
            assert n >= 2
            gif_ms = 0
            for i in range(n):
                check_gif.seek(i)
                gif_ms += int(check_gif.info.get("duration", 0))
            check_gif.seek(0)
            f0 = check_gif.convert("RGB").tobytes()
            check_gif.seek(n // 2)
            fmid = check_gif.convert("RGB").tobytes()
            assert f0 != fmid, f"{out_stem}: GIF frames appear static"
        if scenario == "hero":
            assert 12000 <= gif_ms <= 15500, f"Hero GIF duration out of target range: {gif_ms} ms"
        print(
            f"Wrote {out_gif.relative_to(ROOT)} "
            f"({n} frames, {gif_ms / 1000:.2f}s, {out_gif.stat().st_size // 1024} KiB)"
        )


if __name__ == "__main__":
    main()
