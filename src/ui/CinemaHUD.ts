import { ALL_CHARACTER_IDS, CHARACTER_CATALOG } from '../voxel/CharacterCatalog';
import {
  STORY_ACTS,
  STORY_DURATION,
  getActiveAct,
  getActiveEyeCatch,
  getActiveSubtitle,
} from '../story/StoryTimeline';
import type { CharacterId } from '../story/StoryTypes';
import type { PerfSnapshot, QualityMode } from '../engine/RendererManager';
import type { DebrisTelemetry } from '../engine/ComputeDebrisSystem';
import type { CameraMode } from '../animation/CameraDirector';

export interface HudCallbacks {
  onLaunch: (requestFullscreen: boolean) => void;
  onTogglePlay: () => void;
  onSeek: (timeSeconds: number) => void;
  onReplay: () => void;
  onCycleQuality: () => QualityMode;
  onToggleFps: () => 60 | 120;
  onCycleSpeed: () => number;
  onSelectStandCam: (id: CharacterId | null) => { mode: CameraMode; target: CharacterId | null };
  onToggleFreeCam: () => { mode: CameraMode; target: CharacterId | null };
  onToggleAudio: () => boolean;
  onToggleFullscreen: () => void;
}

function formatTimecode(sec: number): string {
  const clamped = Math.max(0, Math.min(STORY_DURATION, Math.floor(sec)));
  const m = Math.floor(clamped / 60);
  const s = clamped % 60;
  return `${String(m).padStart(2, '0')}:${String(s).padStart(2, '0')}`;
}

/**
 * Manages the full-bleed landscape cinema UI, auto-hiding HUD, 360s seekbar with
 * 5-act markers, 10-character Stand-Cam dock, manual Bullet-Time selector,
 * character/Stand Eye-Catch cards, Japanese subtitles, speedlines, and Android
 * fullscreen/orientation lock helpers.
 */
export class CinemaHUD {
  private readonly root: HTMLElement;
  private readonly titleScreen: HTMLElement;
  private readonly endScreen: HTMLElement;
  private readonly speedlines: HTMLElement;
  private readonly modeBadge: HTMLElement;
  private readonly eyecatchCard: HTMLElement;
  private readonly eyecatchFaction: HTMLElement;
  private readonly eyecatchName: HTMLElement;
  private readonly eyecatchStand: HTMLElement;
  private readonly eyecatchAbility: HTMLElement;
  private readonly actBanner: HTMLElement;
  private readonly actBannerIndex: HTMLElement;
  private readonly actBannerTitle: HTMLElement;
  private readonly actBannerSub: HTMLElement;
  private readonly subtitleRegion: HTMLElement;
  private readonly subtitleSpeaker: HTMLElement;
  private readonly subtitleText: HTMLElement;
  private readonly hudActLabel: HTMLElement;
  private readonly hudTimecode: HTMLElement;
  private readonly hudPerf: HTMLElement;
  private readonly metaBackend: HTMLElement;
  private readonly seekSlider: HTMLInputElement;
  private readonly btnPlayPause: HTMLButtonElement;
  private readonly btnSpeed: HTMLButtonElement;
  private readonly btnQuality: HTMLButtonElement;
  private readonly btnFps: HTMLButtonElement;
  private readonly btnLetterbox: HTMLButtonElement;
  private readonly btnFreecam: HTMLButtonElement;
  private readonly btnSubtitles: HTMLButtonElement;
  private readonly btnAudio: HTMLButtonElement;
  private readonly chapterChips: HTMLButtonElement[];
  private readonly standCamChips = new Map<CharacterId, HTMLButtonElement>();
  private readonly rotateHint: HTMLElement;

  private hudHideTimer: number | null = null;
  private isSeeking = false;
  private letterboxOn = false;
  private subtitlesOn = true;
  private rotateDismissed = false;
  private lastEyeCatchId = '';
  private lastActBannerIdx = -1;
  private currentTimeScale = 1.0;
  private currentCamMode: CameraMode = 'cinematic';
  private currentStandTarget: CharacterId | null = null;
  private wakeLock: { release: () => Promise<void> } | null = null;

  constructor(callbacks: HudCallbacks) {
    this.root = document.getElementById('app-root')!;
    this.titleScreen = document.getElementById('title-screen')!;
    this.endScreen = document.getElementById('end-screen')!;
    this.speedlines = document.getElementById('speedline-overlay')!;
    this.modeBadge = document.getElementById('mode-badge')!;
    this.eyecatchCard = document.getElementById('eyecatch-card')!;
    this.eyecatchFaction = document.getElementById('eyecatch-faction')!;
    this.eyecatchName = document.getElementById('eyecatch-name')!;
    this.eyecatchStand = document.getElementById('eyecatch-stand-name')!;
    this.eyecatchAbility = document.getElementById('eyecatch-ability')!;
    this.actBanner = document.getElementById('act-banner')!;
    this.actBannerIndex = document.getElementById('act-banner-index')!;
    this.actBannerTitle = document.getElementById('act-banner-title')!;
    this.actBannerSub = document.getElementById('act-banner-sub')!;
    this.subtitleRegion = document.getElementById('subtitle-region')!;
    this.subtitleSpeaker = document.getElementById('subtitle-speaker')!;
    this.subtitleText = document.getElementById('subtitle-text')!;
    this.hudActLabel = document.getElementById('hud-act-label')!;
    this.hudTimecode = document.getElementById('hud-timecode')!;
    this.hudPerf = document.getElementById('hud-perf')!;
    this.metaBackend = document.getElementById('meta-backend')!;
    this.seekSlider = document.getElementById('seek-slider') as HTMLInputElement;
    this.btnPlayPause = document.getElementById('btn-play-pause') as HTMLButtonElement;
    this.btnSpeed = document.getElementById('btn-speed') as HTMLButtonElement;
    this.btnQuality = document.getElementById('btn-quality') as HTMLButtonElement;
    this.btnFps = document.getElementById('btn-fps') as HTMLButtonElement;
    this.btnLetterbox = document.getElementById('btn-letterbox') as HTMLButtonElement;
    this.btnFreecam = document.getElementById('btn-freecam') as HTMLButtonElement;
    this.btnSubtitles = document.getElementById('btn-subtitles') as HTMLButtonElement;
    this.btnAudio = document.getElementById('btn-audio') as HTMLButtonElement;
    this.rotateHint = document.getElementById('rotate-hint')!;
    this.chapterChips = Array.from(
      document.querySelectorAll<HTMLButtonElement>('#chapter-buttons .hud-chip'),
    );

    // Populate 10-character Stand-Cam dock chips
    const dockHost = document.getElementById('standcam-dock');
    if (dockHost) {
      for (const id of ALL_CHARACTER_IDS) {
        const spec = CHARACTER_CATALOG[id];
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = 'standcam-chip';
        btn.dataset.char = id;
        btn.textContent = spec.nameJa;
        btn.title = `${spec.nameJa}『${spec.standNameJa}』のスタンド視点へ切替`;
        btn.addEventListener('click', () => {
          const nextTarget = this.currentCamMode === 'standCam' && this.currentStandTarget === id ? null : id;
          const res = callbacks.onSelectStandCam(nextTarget);
          this.syncCameraState(res.mode, res.target);
          this.showHudTemporarily();
        });
        dockHost.appendChild(btn);
        this.standCamChips.set(id, btn);
      }
    }

    // Populate chapter tick marks on seekbar
    const ticksHost = document.getElementById('chapter-ticks');
    if (ticksHost) {
      for (const act of STORY_ACTS) {
        if (act.start === 0) continue;
        const tick = document.createElement('span');
        tick.className = 'chapter-tick';
        tick.style.left = `${(act.start / STORY_DURATION) * 100}%`;
        ticksHost.appendChild(tick);
      }
    }

    // Wire Title Screen buttons
    document.getElementById('btn-launch-fullscreen')?.addEventListener('click', () => {
      callbacks.onLaunch(true);
    });
    document.getElementById('btn-launch-windowed')?.addEventListener('click', () => {
      callbacks.onLaunch(false);
    });

    // Wire End Screen buttons
    document.getElementById('btn-replay')?.addEventListener('click', () => {
      this.hideEndScreen();
      callbacks.onReplay();
    });
    document.getElementById('btn-freecam-end')?.addEventListener('click', () => {
      this.hideEndScreen();
      const res = callbacks.onToggleFreeCam();
      this.syncCameraState(res.mode, res.target);
      this.showHudTemporarily();
    });

    // HUD playback controls
    this.btnPlayPause.addEventListener('click', () => {
      callbacks.onTogglePlay();
      this.showHudTemporarily();
    });

    this.btnSpeed.addEventListener('click', () => {
      const next = callbacks.onCycleSpeed();
      this.setTimeScaleLabel(next);
      this.showHudTemporarily();
    });

    this.seekSlider.addEventListener('input', () => {
      this.isSeeking = true;
      const val = Number(this.seekSlider.value);
      this.hudTimecode.textContent = `${formatTimecode(val)} / 06:00`;
      callbacks.onSeek(val);
      this.showHudTemporarily();
    });
    this.seekSlider.addEventListener('change', () => {
      this.isSeeking = false;
      callbacks.onSeek(Number(this.seekSlider.value));
    });

    this.chapterChips.forEach((chip) => {
      chip.addEventListener('click', () => {
        const idx = Number(chip.dataset.act ?? 0);
        const act = STORY_ACTS[idx];
        if (act) {
          callbacks.onSeek(act.start);
          this.showHudTemporarily();
        }
      });
    });

    this.btnQuality.addEventListener('click', () => {
      const mode = callbacks.onCycleQuality();
      this.btnQuality.textContent =
        mode === 'ultra-drs' ? 'ULTRA · DRS' : mode === 'high-drs' ? 'HIGH · DRS' : 'FIXED ULTRA';
      this.showHudTemporarily();
    });

    this.btnFps.addEventListener('click', () => {
      const fps = callbacks.onToggleFps();
      this.btnFps.textContent = `${fps}FPS`;
      this.btnFps.classList.toggle('active', fps === 120);
      this.showHudTemporarily();
    });

    this.btnLetterbox.addEventListener('click', () => {
      this.letterboxOn = !this.letterboxOn;
      this.root.classList.toggle('letterbox-active', this.letterboxOn);
      this.btnLetterbox.classList.toggle('active', this.letterboxOn);
      this.showHudTemporarily();
    });

    this.btnFreecam.addEventListener('click', () => {
      const res = callbacks.onToggleFreeCam();
      this.syncCameraState(res.mode, res.target);
      this.showHudTemporarily();
    });

    this.btnSubtitles.addEventListener('click', () => {
      this.subtitlesOn = !this.subtitlesOn;
      this.subtitleRegion.classList.toggle('subtitles-off', !this.subtitlesOn);
      this.btnSubtitles.textContent = this.subtitlesOn ? '字幕 ON' : '字幕 OFF';
      this.showHudTemporarily();
    });

    this.btnAudio.addEventListener('click', () => {
      const muted = callbacks.onToggleAudio();
      this.btnAudio.textContent = muted ? '音声 OFF' : '音声 ON';
      this.showHudTemporarily();
    });

    document.getElementById('btn-fullscreen')?.addEventListener('click', () => {
      callbacks.onToggleFullscreen();
      this.showHudTemporarily();
    });

    document.getElementById('btn-rotate-dismiss')?.addEventListener('click', () => {
      this.rotateDismissed = true;
      this.rotateHint.classList.add('hidden');
    });

    const stage = document.getElementById('canvas-stage');
    stage?.addEventListener('pointerdown', () => {
      if (this.titleScreen.classList.contains('hidden')) {
        this.showHudTemporarily();
      }
    });

    window.addEventListener('resize', () => this.checkOrientationHint());
    this.checkOrientationHint();
  }

  public setBackendLabel(backend: 'WebGPU' | 'WebGL2', debris: DebrisTelemetry): void {
    const modeTag = debris.mode === 'WebGPU-Compute' ? `16K COMPUTE` : `${debris.maxCount} INSTANCED`;
    this.metaBackend.textContent = `RENDERER: ${backend} · GTAO + ${modeTag} · v2 DIRECTOR'S CUT`;
  }

  public hideTitleScreen(): void {
    this.titleScreen.classList.add('hidden');
    this.showHudTemporarily();
  }

  public showEndScreen(): void {
    this.endScreen.classList.remove('hidden');
  }

  public hideEndScreen(): void {
    this.endScreen.classList.add('hidden');
  }

  public setPlayingState(playing: boolean): void {
    this.btnPlayPause.textContent = playing ? '一時停止' : '再生';
  }

  public setTimeScaleLabel(scale: number): void {
    this.currentTimeScale = scale;
    this.btnSpeed.textContent = `${scale.toFixed(scale === 0.25 ? 2 : 1)}x`;
    this.btnSpeed.classList.toggle('active', scale !== 1.0);
    this.refreshModeBadge();
  }

  public syncCameraState(mode: CameraMode, target: CharacterId | null): void {
    this.currentCamMode = mode;
    this.currentStandTarget = target;
    this.btnFreecam.textContent =
      mode === 'free' ? 'フリーカメラ' : mode === 'standCam' ? 'スタンド視点' : '演出カメラ';
    this.btnFreecam.classList.toggle('active', mode !== 'cinematic');

    for (const [id, btn] of this.standCamChips.entries()) {
      btn.classList.toggle('active', mode === 'standCam' && target === id);
    }
    this.refreshModeBadge();
  }

  private refreshModeBadge(): void {
    const parts: string[] = [];
    if (this.currentCamMode === 'standCam' && this.currentStandTarget) {
      const spec = CHARACTER_CATALOG[this.currentStandTarget];
      parts.push(`STAND-CAM: ${spec.nameJa}『${spec.standNameJa}』`);
    } else if (this.currentCamMode === 'free') {
      parts.push('FREE-CAM 360°');
    }
    if (this.currentTimeScale !== 1.0) {
      const label = this.currentTimeScale < 1.0 ? 'BULLET-TIME' : 'FAST';
      parts.push(`${label} ${this.currentTimeScale}x`);
    }
    if (parts.length > 0 && this.titleScreen.classList.contains('hidden')) {
      this.modeBadge.textContent = parts.join('  ·  ');
      this.modeBadge.classList.remove('hidden');
    } else {
      this.modeBadge.classList.add('hidden');
    }
  }

  public showHudTemporarily(): void {
    this.root.classList.add('hud-visible');
    if (this.hudHideTimer !== null) {
      window.clearTimeout(this.hudHideTimer);
    }
    this.hudHideTimer = window.setTimeout(() => {
      if (!this.isSeeking) {
        this.root.classList.remove('hud-visible');
      }
    }, 3800);
  }

  public async enterLandscapeFullscreen(): Promise<void> {
    try {
      if (!document.fullscreenElement && document.documentElement.requestFullscreen) {
        await document.documentElement.requestFullscreen({ navigationUI: 'hide' });
      }
    } catch {
      // Non-fatal
    }

    try {
      const orient = screen.orientation as ScreenOrientation & {
        lock?: (o: string) => Promise<void>;
      };
      if (orient && typeof orient.lock === 'function') {
        await orient.lock('landscape');
      }
    } catch {
      // Android 17 multi-window or desktop may ignore orientation lock
    }

    try {
      const nav = navigator as Navigator & {
        wakeLock?: { request: (type: 'screen') => Promise<{ release: () => Promise<void> }> };
      };
      if (nav.wakeLock && !this.wakeLock) {
        this.wakeLock = await nav.wakeLock.request('screen');
      }
    } catch {
      // Optional
    }
  }

  public async toggleFullscreen(): Promise<void> {
    if (document.fullscreenElement) {
      try {
        await document.exitFullscreen();
      } catch {
        // Ignore
      }
    } else {
      await this.enterLandscapeFullscreen();
    }
  }

  private checkOrientationHint(): void {
    if (this.rotateDismissed) return;
    const isPortrait = window.innerHeight > window.innerWidth * 1.05;
    this.rotateHint.classList.toggle('hidden', !isPortrait);
  }

  public update(
    t: number,
    speedlineIntensity: number,
    perf: PerfSnapshot,
    debris: DebrisTelemetry,
    visibleMap: Record<CharacterId, boolean>,
  ): void {
    const act = getActiveAct(t);

    if (!this.isSeeking) {
      this.seekSlider.value = String(t);
    }
    this.hudTimecode.textContent = `${formatTimecode(t)} / 06:00`;
    this.hudActLabel.textContent = act.title;
    const gtaoTag = perf.gtaoEnabled ? (perf.thermalThrottled ? 'GTAO-4' : 'GTAO-8') : 'AO-OFF';
    const debrisTag =
      debris.mode === 'WebGPU-Compute'
        ? `GPU ${Math.round(debris.activeCount / 1000)}K`
        : `DBR ${debris.activeCount}`;
    this.hudPerf.textContent = `${perf.backend} · ${perf.fps}FPS · DRS ${Math.round(perf.drsScale * 100)}% · ${gtaoTag} · ${debrisTag}`;

    this.chapterChips.forEach((chip, idx) => {
      chip.classList.toggle('active', idx === act.index);
    });

    // Update on-stage availability indicator for all 10 Stand-Cam dock chips
    for (const [id, btn] of this.standCamChips.entries()) {
      btn.classList.toggle('offstage', !visibleMap[id]);
    }
    this.refreshModeBadge();

    this.speedlines.style.opacity = String(Math.min(1, Math.max(0, speedlineIntensity)));

    const actElapsed = t - act.start;
    const showBanner =
      this.titleScreen.classList.contains('hidden') && actElapsed >= 0.25 && actElapsed <= 4.1;
    if (showBanner) {
      if (this.lastActBannerIdx !== act.index) {
        this.lastActBannerIdx = act.index;
        this.actBannerIndex.textContent = act.code;
        this.actBannerTitle.textContent = act.title;
        this.actBannerSub.textContent = act.subtitle;
      }
      this.actBanner.classList.add('visible');
    } else {
      this.actBanner.classList.remove('visible');
    }

    const eyeCatch = getActiveEyeCatch(t);
    if (eyeCatch && this.titleScreen.classList.contains('hidden')) {
      if (this.lastEyeCatchId !== eyeCatch.characterId) {
        this.lastEyeCatchId = eyeCatch.characterId;
        const spec = CHARACTER_CATALOG[eyeCatch.characterId];
        this.eyecatchFaction.textContent = spec.factionLabel;
        this.eyecatchName.textContent = spec.nameJa;
        this.eyecatchStand.textContent = `『${spec.standNameJa}』`;
        this.eyecatchAbility.textContent = spec.standAbilityJa;
        this.eyecatchCard.classList.remove('faction-boss', 'faction-ally');
        if (spec.faction === 'boss' || spec.faction === 'minion') {
          this.eyecatchCard.classList.add('faction-boss');
        } else if (spec.faction === 'ally') {
          this.eyecatchCard.classList.add('faction-ally');
        }
      }
      this.eyecatchCard.classList.add('visible');
    } else {
      this.eyecatchCard.classList.remove('visible');
    }

    const sub = getActiveSubtitle(t);
    if (sub && this.subtitlesOn && this.titleScreen.classList.contains('hidden')) {
      this.subtitleSpeaker.textContent = sub.speaker;
      this.subtitleText.textContent = sub.text;
      this.subtitleRegion.classList.add('visible');
    } else {
      this.subtitleRegion.classList.remove('visible');
    }
  }
}
