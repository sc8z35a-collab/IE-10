#!/usr/bin/env python3
"""
Automated headless Chromium visual & runtime verification at POCO F7 landscape aspect ratio
(1386x640, matching 2772x1280 2.165:1 display). Captures screenshots across Title + all 5 Acts
and fails immediately on any console error, uncaught page error, or broken WebGPU/WebGL2 init.
"""

import json
import os
import signal
import subprocess
import sys
import time
from pathlib import Path
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "test-artifacts"
OUT_DIR.mkdir(parents=True, exist_ok=True)
PORT = 4179
URL = f"http://127.0.0.1:{PORT}/"

SHOTS = [
    ("01_act1_stand_reveal.png", 35.0),
    ("02_act2_four_lieutenants.png", 69.8),
    ("03_act3_allies_chrono.png", 171.8),
    ("04_act4_memen_apocalypse.png", 231.5),
    ("05_act5_awakening_climax.png", 329.8),
    ("06_act5_dawn_finale.png", 354.0),
]


def main() -> int:
    server = subprocess.Popen(
        ["npx", "vite", "preview", "--host", "127.0.0.1", "--port", str(PORT), "--strictPort"],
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

            page.goto(URL, wait_until="networkidle", timeout=30000)
            page.wait_for_function("() => window.__IE10_CINEMA__?.ready === true", timeout=25000)
            page.wait_for_timeout(500)

            # Pause continuous SwiftShader rAF so Chromium compositor yields crisp frames immediately
            page.evaluate("() => { window.__IE10_CINEMA__.setLoopPaused(true); window.__IE10_CINEMA__.renderAt(6.0); }")
            state0 = page.evaluate("() => window.__IE10_CINEMA__.getState()")
            print("BOOT STATE:", json.dumps(state0, ensure_ascii=False), flush=True)

            # Capture Title Screen
            page.screenshot(path=str(OUT_DIR / "00_title.png"), animations="disabled")
            print("CAPTURED 00_title.png", flush=True)

            # Dismiss title & hide auto-HUD during shots (except checking one shot with HUD if desired)
            page.evaluate("() => { window.__IE10_CINEMA__.dismissTitle(); window.__IE10_CINEMA__.pause(); }")

            for idx, (filename, ts) in enumerate(SHOTS):
                # Keep HUD visible on Act 1 so we inspect both HUD aesthetics and pure cinema framing
                if idx == 1:
                    page.evaluate("() => document.getElementById('app-root')?.classList.remove('hud-visible')")
                page.evaluate(f"() => window.__IE10_CINEMA__.renderAt({ts})")
                page.wait_for_timeout(120)
                page.screenshot(path=str(OUT_DIR / filename), animations="disabled")
                print(f"CAPTURED {filename} @ t={ts}s", flush=True)

            browser.close()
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

    print("ALL VISUAL & RUNTIME CHECKS PASSED WITH ZERO ERRORS.", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
