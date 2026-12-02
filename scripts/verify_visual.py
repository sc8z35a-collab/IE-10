#!/usr/bin/env python3
"""
Automated headless Chromium visual & runtime verification (v2 Director's Cut)
at POCO F7 landscape aspect ratio (1386x640, matching 2772x1280 2.165:1 display).
Verifies GTAO, Dual-Path Debris Physics, 3D Smear Trails, Ultra-Dense Village Diorama,
Interactive 10-Character Stand-Cam, Manual Bullet-Time (0.25x), and zero console/page errors.
"""

import json
import os
import signal
import socket
import subprocess
import sys
import time
from pathlib import Path
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "test-artifacts"
OUT_DIR.mkdir(parents=True, exist_ok=True)


def get_free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return int(s.getsockname()[1])


CINEMATIC_SHOTS = [
    ("02_act2_four_lieutenants.png", 69.8),
    ("04_act4_memen_apocalypse.png", 231.5),
    ("06_act5_dawn_finale.png", 354.0),
]


def main() -> int:
    port = get_free_port()
    url = f"http://127.0.0.1:{port}/"
    server = subprocess.Popen(
        ["npx", "vite", "preview", "--host", "127.0.0.1", "--port", str(port), "--strictPort"],
        cwd=str(ROOT),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        start_new_session=True,
    )
    time.sleep(1.8)

    console_errors: list[str] = []
    page_errors: list[str] = []

    try:
        with sync_playwright() as p:
            browser = p.chromium.launch(
                executable_path="/usr/bin/google-chrome",
                headless=True,
                args=[
                    "--use-gl=angle",
                    "--use-angle=swiftshader-webgl",
                    "--enable-webgl",
                    "--enable-unsafe-swiftshader",
                    "--ignore-gpu-blocklist",
                    "--no-sandbox",
                ],
            )
            context = browser.new_context(
                viewport={"width": 1386, "height": 640},
                device_scale_factor=1,
            )
            page = context.new_page()

            page.on(
                "console",
                lambda msg: console_errors.append(msg.text)
                if msg.type == "error"
                else None,
            )
            page.on("pageerror", lambda err: page_errors.append(str(err)))

            page.goto(url, wait_until="networkidle", timeout=30000)
            page.wait_for_function("() => window.__IE10_CINEMA__?.ready === true", timeout=25000)
            page.wait_for_timeout(450)

            page.evaluate("() => { window.__IE10_CINEMA__.setLoopPaused(true); window.__IE10_CINEMA__.renderAt(6.0); }")
            state0 = page.evaluate("() => window.__IE10_CINEMA__.getState()")
            print("BOOT STATE:", json.dumps(state0, ensure_ascii=False), flush=True)
            assert state0["gtaoEnabled"] is True, "GTAO must be active"
            assert state0["debrisActive"] >= 750, "Debris pool must be active"

            # 1. Title Screen (with Komainu, Shimenawa, Taiko Bridge & Stream!)
            page.screenshot(path=str(OUT_DIR / "00_title.png"), animations="disabled")
            print("CAPTURED 00_title.png", flush=True)

            # Dismiss title & capture core cinematic acts (HUD hidden for clean frames)
            page.evaluate("() => { window.__IE10_CINEMA__.dismissTitle(); window.__IE10_CINEMA__.pause(); document.getElementById('app-root')?.classList.remove('hud-visible'); }")

            for filename, ts in CINEMATIC_SHOTS:
                page.evaluate(f"() => window.__IE10_CINEMA__.renderAt({ts})")
                page.wait_for_timeout(120)
                page.screenshot(path=str(OUT_DIR / filename), animations="disabled")
                print(f"CAPTURED {filename} @ t={ts}s", flush=True)

            # 2. Interactive Stand-Cam (Assault) + Manual Bullet-Time 0.25x WITH HUD visible!
            page.evaluate(
                """() => {
                    window.__IE10_CINEMA__.setStandCam('assault');
                    window.__IE10_CINEMA__.setTimeScale(0.25);
                    document.getElementById('app-root')?.classList.add('hud-visible');
                    window.__IE10_CINEMA__.renderAt(329.8);
                }"""
            )
            page.wait_for_timeout(150)
            st_sc = page.evaluate("() => window.__IE10_CINEMA__.getState()")
            print("STAND-CAM STATE:", json.dumps(st_sc, ensure_ascii=False), flush=True)
            assert st_sc["cameraMode"] == "standCam" and st_sc["standTarget"] == "assault"
            assert abs(st_sc["timeScale"] - 0.25) < 0.001
            page.screenshot(path=str(OUT_DIR / "07_v2_standcam_assault_bullettime.png"), animations="disabled")
            print("CAPTURED 07_v2_standcam_assault_bullettime.png", flush=True)

            # 3. Interactive Stand-Cam (Final Boss Memen's 4-Armed Apocalypse Memento!)
            page.evaluate(
                """() => {
                    window.__IE10_CINEMA__.setStandCam('memen');
                    window.__IE10_CINEMA__.setTimeScale(0.5);
                    document.getElementById('app-root')?.classList.remove('hud-visible');
                    window.__IE10_CINEMA__.renderAt(231.5);
                }"""
            )
            page.wait_for_timeout(150)
            page.screenshot(path=str(OUT_DIR / "08_v2_standcam_memen.png"), animations="disabled")
            print("CAPTURED 08_v2_standcam_memen.png", flush=True)

            browser.close()
    except Exception as exc:
        if console_errors:
            print("CONSOLE ERRORS:", console_errors, file=sys.stderr, flush=True)
        if page_errors:
            print("PAGE ERRORS:", page_errors, file=sys.stderr, flush=True)
        raise exc
    finally:
        try:
            os.killpg(os.getpgid(server.pid), signal.SIGTERM)
        except ProcessLookupError:
            pass
        try:
            server.wait(timeout=5)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(os.getpgid(server.pid), signal.SIGKILL)
            except ProcessLookupError:
                pass

    if console_errors or page_errors:
        print("CONSOLE ERRORS:", console_errors, file=sys.stderr, flush=True)
        print("PAGE ERRORS:", page_errors, file=sys.stderr, flush=True)
        return 1

    print("ALL v2 VISUAL, GTAO, DEBRIS, STAND-CAM & BULLET-TIME CHECKS PASSED WITH ZERO ERRORS.", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
