import './style.css';
import * as THREE from 'three';
import { RendererManager, type QualityMode } from './engine/RendererManager';
import { EnvironmentSystem } from './engine/EnvironmentSystem';
import { VfxSystem } from './engine/VfxSystem';
import { ComputeDebrisSystem, type DebrisTelemetry } from './engine/ComputeDebrisSystem';
import { TrailSystem } from './engine/TrailSystem';
import { ALL_CHARACTER_IDS, CHARACTER_CATALOG } from './voxel/CharacterCatalog';
import { buildCharacterRig, type CharacterRig } from './voxel/CharacterBuilder';
import { evaluateCharacterTrack, updateCharacterRig } from './animation/RigAnimator';
import { CameraDirector, type CameraMode } from './animation/CameraDirector';
import {
  CAMERA_SHOTS,
  CHARACTER_TRACKS,
  STORY_DURATION,
  VFX_EVENTS,
  evaluateVisualGrade,
} from './story/StoryTimeline';
import type { CharacterId } from './story/StoryTypes';
import { SynthAudioEngine } from './audio/SynthAudioEngine';
import { CinemaHUD } from './ui/CinemaHUD';

// Peak combat impact timestamps where a 50ms sakuga hitstop emphasis triggers (Q6:A)
const HITSTOP_TIMESTAMPS: readonly number[] = [
  69.1, 130.6, 149.6, 188.2, 230.2, 276.2, 286.2, 328.7, 336.1,
];

interface DebugCinemaHandle {
  ready: boolean;
  backend: 'WebGPU' | 'WebGL2';
  seekTo: (t: number) => void;
  pause: () => void;
  play: () => void;
  dismissTitle: () => void;
  setFreeCam: (enabled: boolean) => void;
  setStandCam: (id: CharacterId | null) => void;
  setTimeScale: (scale: number) => void;
  setLoopPaused: (paused: boolean) => void;
  renderAt: (t: number) => void;
  getState: () => {
    t: number;
    playing: boolean;
    backend: 'WebGPU' | 'WebGL2';
    fps: number;
    drsScale: number;
    gtaoEnabled: boolean;
    debrisMode: DebrisTelemetry['mode'];
    debrisActive: number;
    cameraMode: CameraMode;
    standTarget: CharacterId | null;
    timeScale: number;
    characterCount: number;
    totalVoxels: number;
  };
}

declare global {
  interface Window {
    __IE10_CINEMA__?: DebugCinemaHandle;
  }
}

async function bootstrap(): Promise<void> {
  const stage = document.getElementById('canvas-stage');
  if (!stage) throw new Error('Missing #canvas-stage container');

  const scene = new THREE.Scene();
  scene.background = new THREE.Color(0x0b0b0f);

  const envSystem = new EnvironmentSystem(scene);
  let computeDebris: ComputeDebrisSystem | null = null;

  const rendererMgr = new RendererManager(
    stage,
    (shadowSize) => {
      envSystem.setShadowResolution(shadowSize);
    },
    (throttled) => {
      computeDebris?.setThermalThrottle(throttled);
    },
  );

  const aspect =
    (stage.clientWidth || window.innerWidth) / Math.max(1, stage.clientHeight || window.innerHeight);
  const cameraDirector = new CameraDirector(rendererMgr.renderer.domElement, aspect, CAMERA_SHOTS);

  // Build all 10 articulated micro-voxel characters & 10 full voxel Stands
  const rigs = {} as Record<CharacterId, CharacterRig>;
  let totalVoxels = envSystem.village.totalVoxels;
  for (const id of ALL_CHARACTER_IDS) {
    const rig = buildCharacterRig(CHARACTER_CATALOG[id]);
    scene.add(rig.root);
    rigs[id] = rig;
    totalVoxels += rig.totalVoxels;
  }

  // Deterministic VFX, 3D Kinetic Smear Trails & Crater Decals, and Procedural Audio
  const vfxSystem = new VfxSystem(scene, VFX_EVENTS);
  const trailSystem = new TrailSystem(scene, rigs, VFX_EVENTS);
  const audioEngine = new SynthAudioEngine();

  let currentTime = 0;
  let timeScale = 1.0;
  let playing = false;
  let started = false;
  let ended = false;
  let hitstopRemainingSec = 0;
  const triggeredHitstops = new Set<number>();
  let lastFrameMs = performance.now();

  const qualityCycle: QualityMode[] = ['ultra-drs', 'high-drs', 'fixed-ultra'];
  const speedCycle: readonly number[] = [1.0, 0.25, 0.5, 2.0];

  const hud = new CinemaHUD({
    onLaunch: (wantFullscreen) => {
      started = true;
      ended = false;
      playing = true;
      currentTime = 0;
      hitstopRemainingSec = 0;
      triggeredHitstops.clear();
      trailSystem.clearTrails();
      computeDebris?.reset();
      audioEngine.unlock();
      audioEngine.setTimeScale(timeScale);
      audioEngine.onSeek(0);
      audioEngine.setPlaying(true);
      hud.hideTitleScreen();
      hud.hideEndScreen();
      hud.setPlayingState(true);
      if (wantFullscreen) {
        void hud.enterLandscapeFullscreen();
      }
    },
    onTogglePlay: () => {
      if (!started) return;
      playing = !playing;
      if (playing && ended) {
        ended = false;
        currentTime = 0;
        triggeredHitstops.clear();
        hud.hideEndScreen();
        audioEngine.onSeek(0);
      }
      audioEngine.setPlaying(playing);
      hud.setPlayingState(playing);
    },
    onSeek: (t) => {
      currentTime = Math.max(0, Math.min(STORY_DURATION, t));
      ended = currentTime >= STORY_DURATION;
      hitstopRemainingSec = 0;
      triggeredHitstops.clear();
      trailSystem.clearTrails();
      if (!ended) hud.hideEndScreen();
      audioEngine.onSeek(currentTime);
    },
    onReplay: () => {
      currentTime = 0;
      ended = false;
      playing = true;
      timeScale = 1.0;
      hitstopRemainingSec = 0;
      triggeredHitstops.clear();
      trailSystem.clearTrails();
      computeDebris?.reset();
      cameraDirector.setFreeCamera(false);
      hud.syncCameraState('cinematic', null);
      hud.setTimeScaleLabel(1.0);
      audioEngine.unlock();
      audioEngine.setTimeScale(1.0);
      audioEngine.onSeek(0);
      audioEngine.setPlaying(true);
      hud.setPlayingState(true);
    },
    onCycleQuality: () => {
      const idx = (qualityCycle.indexOf(rendererMgr.qualityMode) + 1) % qualityCycle.length;
      const next = qualityCycle[idx]!;
      rendererMgr.setQualityMode(next);
      return next;
    },
    onToggleFps: () => {
      const next = rendererMgr.targetFps === 60 ? 120 : 60;
      rendererMgr.setTargetFps(next);
      return next;
    },
    onCycleSpeed: () => {
      const idx = (speedCycle.indexOf(timeScale) + 1) % speedCycle.length;
      timeScale = speedCycle[idx] ?? 1.0;
      audioEngine.setTimeScale(timeScale);
      return timeScale;
    },
    onSelectStandCam: (id) => {
      cameraDirector.setStandCam(id);
      return { mode: cameraDirector.getMode(), target: cameraDirector.getStandTarget() };
    },
    onToggleFreeCam: () => {
      const nextFree = !cameraDirector.isFreeCamera();
      cameraDirector.setFreeCamera(nextFree);
      return { mode: cameraDirector.getMode(), target: cameraDirector.getStandTarget() };
    },
    onToggleAudio: () => {
      audioEngine.unlock();
      const nextMuted = !audioEngine.isMuted();
      audioEngine.setMuted(nextMuted);
      return nextMuted;
    },
    onToggleFullscreen: () => {
      void hud.toggleFullscreen();
    },
  });

  // Initialize WebGPU (with automatic WebGL2 fallback) + TSL RenderPipeline + GTAO
  const backend = await rendererMgr.init(scene, cameraDirector.camera);

  // Initialize Dual-Path WebGPU 16K Compute Destruction / WebGL2 1.5K Instanced Debris!
  computeDebris = new ComputeDebrisSystem(scene, backend);
  hud.setBackendLabel(backend, computeDebris.getTelemetry());

  const handleResize = () => {
    rendererMgr.resize(
      stage.clientWidth || window.innerWidth,
      stage.clientHeight || window.innerHeight,
      cameraDirector.camera,
    );
  };
  window.addEventListener('resize', handleResize);
  window.addEventListener('orientationchange', () => {
    window.setTimeout(handleResize, 120);
  });

  // Desktop keyboard shortcuts (Space, Arrows, F, [, ] for Bullet-Time, 1-9/0 for Stand-Cam!)
  window.addEventListener('keydown', (e) => {
    if (!started) return;
    if (e.code === 'Space') {
      e.preventDefault();
      playing = !playing;
      audioEngine.setPlaying(playing);
      hud.setPlayingState(playing);
      hud.showHudTemporarily();
    } else if (e.code === 'ArrowRight') {
      currentTime = Math.min(STORY_DURATION, currentTime + 5);
      audioEngine.onSeek(currentTime);
      hud.showHudTemporarily();
    } else if (e.code === 'ArrowLeft') {
      currentTime = Math.max(0, currentTime - 5);
      audioEngine.onSeek(currentTime);
      hud.showHudTemporarily();
    } else if (e.code === 'BracketLeft') {
      timeScale = timeScale <= 0.25 ? 0.25 : timeScale <= 0.5 ? 0.25 : 0.5;
      audioEngine.setTimeScale(timeScale);
      hud.setTimeScaleLabel(timeScale);
      hud.showHudTemporarily();
    } else if (e.code === 'BracketRight') {
      timeScale = timeScale >= 1.0 ? 2.0 : 1.0;
      audioEngine.setTimeScale(timeScale);
      hud.setTimeScaleLabel(timeScale);
      hud.showHudTemporarily();
    } else if (e.code === 'KeyF') {
      void hud.toggleFullscreen();
    }
  });

  let loopPaused = false;
  const visibleMap = {} as Record<CharacterId, boolean>;
  const motionTrailMap = {} as Record<CharacterId, { charTrail: boolean; standTrail: boolean }>;

  const renderAtTime = (evalTime: number, dt: number, snapCamera = false): void => {
    // 1. Update dynamic village environment, stream, Shimenawa, Torii fracture, maple leaves & lightning
    const env = envSystem.update(evalTime);

    // 2. Evaluate and animate all 10 characters & 10 articulated voxel Stands
    for (const id of ALL_CHARACTER_IDS) {
      const state = evaluateCharacterTrack(CHARACTER_TRACKS[id], evalTime);
      updateCharacterRig(rigs[id], state, evalTime, dt, scene);
      visibleMap[id] = state.visible;
      motionTrailMap[id] = {
        charTrail:
          state.action === 'martialCombo' ||
          state.action === 'leap' ||
          state.action === 'backflip' ||
          state.action === 'wallKick' ||
          state.action === 'barrageSync' ||
          state.action === 'ultimateBurst',
        standTrail:
          state.standAction === 'barrage' ||
          state.standAction === 'heavyStrike' ||
          state.standAction === 'drillSurge' ||
          state.standAction === 'cataclysm' ||
          state.standAction === 'awakenedStrike',
      };
    }

    // Ensure world matrices reflect latest rig poses before reading wrist anchors & Stand-Cam targets
    scene.updateMatrixWorld(false);

    // 3. Update 3D Kinetic Smear Ribbon Trails & Ground Scorch Craters
    trailSystem.update(evalTime, rigs, motionTrailMap);

    // 4. Update GPU-instanced VFX & extract top 2 active battle lights + compute debris shock impulse
    vfxSystem.update(evalTime, env);

    let lightA: { x: number; y: number; z: number; color: number; intensity: number } | null = null;
    let lightB: { x: number; y: number; z: number; color: number; intensity: number } | null = null;
    let shockOrigin: [number, number, number] = [0, 1.2, -4.5];
    let shockStrength = 0;

    for (let i = 0; i < VFX_EVENTS.length; i++) {
      const ev = VFX_EVENTS[i]!;
      const localT = evalTime - ev.t;
      if (localT >= 0 && localT <= ev.duration && ev.type !== 'onomatopoeia') {
        const p = localT / Math.max(0.001, ev.duration);
        const envIntensity = Math.sin(p * Math.PI);
        const lightEntry = {
          x: ev.origin[0],
          y: ev.origin[1],
          z: ev.origin[2],
          color: ev.color,
          intensity: 9.5 * envIntensity * (ev.scale ?? 1.0),
        };
        if (!lightA) lightA = lightEntry;
        else if (!lightB) lightB = lightEntry;

        if (
          ev.type === 'memenCataclysm' ||
          ev.type === 'drillQuake' ||
          ev.type === 'shockwave' ||
          ev.type === 'awakeningBeam'
        ) {
          const pulse = Math.max(0, 1 - p * 2.2) * (ev.scale ?? 1.0);
          if (pulse > shockStrength) {
            shockStrength = pulse;
            shockOrigin = [ev.origin[0], ev.origin[1] + 0.8, ev.origin[2]];
          }
        }
      }
    }
    envSystem.setBattleLights(lightA, lightB);

    // 5. Step Dual-Path WebGPU 16K Compute Destruction / WebGL2 1.5K Instanced Debris Physics
    const activeDebrisLevel =
      evalTime >= 344 ? 0 : Math.max(env.destructionLevel, shockStrength * 0.45);
    computeDebris?.update(rendererMgr.renderer, evalTime, dt, {
      origin: shockOrigin,
      strength: shockStrength,
      vortex: env.skyRiftIntensity,
      destruction: activeDebrisLevel,
    });

    // 6. Evaluate JoJo color grade & post-processing parameters
    const grade = evaluateVisualGrade(evalTime);

    // 7. Update CameraDirector (Cinematic / Stand-Cam / Free-Cam)
    const camResult = cameraDirector.update(
      evalTime,
      grade.shockStrength * 0.25,
      rigs,
      dt,
      snapCamera,
    );

    // 8. Push uniforms to TSL RenderPipeline (GTAO + DoF + Bloom + Radial + CA + Hue + Shock) & render
    const bulletRadialBoost = timeScale <= 0.5 ? 0.14 : 0;
    const bulletChromaticBoost = timeScale <= 0.3 ? 0.004 : 0;
    rendererMgr.updatePostGrade({
      bloomStrength: env.phase === 'apocalypse' ? 0.38 : env.phase === 'dawn' ? 0.3 : 0.28,
      dofFocus: camResult.dofFocus,
      dofBokeh: camResult.dofBokeh * 0.55,
      radialBlurWeight: Math.min(0.65, grade.radialBlur * 0.65 + bulletRadialBoost),
      chromaticStrength: grade.chromatic * 0.011 + bulletChromaticBoost,
      hueShift: grade.hueShift,
      saturationBoost: timeScale <= 0.3 ? Math.max(grade.saturation, 1.2) : grade.saturation,
      flash: Math.min(0.24, Math.max(grade.flash * 0.38, env.lightningFlash * 0.14)),
      vignette: timeScale <= 0.3 ? 0.44 : env.phase === 'apocalypse' ? 0.42 : 0.28,
      shockCenterX: grade.shockCenterX,
      shockCenterY: grade.shockCenterY,
      shockStrength: grade.shockStrength * 0.45,
      shockPhase: grade.shockPhase,
    });
    rendererMgr.render(scene, cameraDirector.camera);

    // 9. Update synchronized procedural audio & cinema HUD
    if (started) {
      audioEngine.update(evalTime, VFX_EVENTS);
      const debrisTel = computeDebris?.getTelemetry() ?? {
        mode: 'WebGL2-Instanced' as const,
        maxCount: 0,
        activeCount: 0,
      };
      hud.update(evalTime, grade.speedlines, rendererMgr.getPerfSnapshot(), debrisTel, visibleMap);
    }
  };

  window.__IE10_CINEMA__ = {
    ready: true,
    backend,
    seekTo: (t: number) => {
      currentTime = Math.max(0, Math.min(STORY_DURATION, t));
      ended = currentTime >= STORY_DURATION;
      if (!ended) hud.hideEndScreen();
      trailSystem.clearTrails();
      audioEngine.onSeek(currentTime);
    },
    pause: () => {
      playing = false;
      audioEngine.setPlaying(false);
      hud.setPlayingState(false);
    },
    play: () => {
      started = true;
      playing = true;
      hud.hideTitleScreen();
      hud.setPlayingState(true);
    },
    dismissTitle: () => {
      started = true;
      hud.hideTitleScreen();
    },
    setFreeCam: (enabled: boolean) => {
      cameraDirector.setFreeCamera(enabled);
      hud.syncCameraState(cameraDirector.getMode(), cameraDirector.getStandTarget());
    },
    setStandCam: (id: CharacterId | null) => {
      cameraDirector.setStandCam(id);
      hud.syncCameraState(cameraDirector.getMode(), cameraDirector.getStandTarget());
    },
    setTimeScale: (scale: number) => {
      timeScale = Math.max(0.25, Math.min(2.0, scale));
      audioEngine.setTimeScale(timeScale);
      hud.setTimeScaleLabel(timeScale);
    },
    setLoopPaused: (paused: boolean) => {
      loopPaused = paused;
    },
    renderAt: (t: number) => {
      currentTime = Math.max(0, Math.min(STORY_DURATION, t));
      ended = currentTime >= STORY_DURATION;
      if (!ended) hud.hideEndScreen();
      trailSystem.clearTrails();
      // Step 6 ticks so 3D smear ribbons, springs, compute/instanced debris & Stand-Cam settle crisply
      for (let i = 5; i >= 1; i--) {
        renderAtTime(Math.max(0, currentTime - i * 0.016), 0.016, i === 5);
      }
      renderAtTime(currentTime, 0.016, true);
    },
    getState: () => {
      const perf = rendererMgr.getPerfSnapshot();
      const debrisTel = computeDebris?.getTelemetry() ?? {
        mode: 'WebGL2-Instanced' as const,
        maxCount: 0,
        activeCount: 0,
      };
      return {
        t: currentTime,
        playing,
        backend: perf.backend,
        fps: perf.fps,
        drsScale: perf.drsScale,
        gtaoEnabled: perf.gtaoEnabled,
        debrisMode: debrisTel.mode,
        debrisActive: debrisTel.activeCount,
        cameraMode: cameraDirector.getMode(),
        standTarget: cameraDirector.getStandTarget(),
        timeScale,
        characterCount: ALL_CHARACTER_IDS.length,
        totalVoxels,
      };
    },
  };

  // Main high-precision cinema render loop with Manual Bullet-Time & 50ms Combat Hitstop
  const renderLoop = (nowMs: number) => {
    requestAnimationFrame(renderLoop);
    if (loopPaused) return;

    const deltaMs = nowMs - lastFrameMs;
    lastFrameMs = nowMs;
    const realDt = Math.min(0.05, Math.max(0.001, deltaMs / 1000));
    rendererMgr.recordFrameTiming(deltaMs);

    const evalTime = started ? currentTime : (nowMs * 0.0005) % 14;
    let simDt = realDt * timeScale;

    if (started && playing && !ended) {
      if (hitstopRemainingSec > 0) {
        hitstopRemainingSec = Math.max(0, hitstopRemainingSec - realDt);
        simDt = 0.001; // crisp 50ms sakuga impact freeze-frame!
      } else {
        const nextTime = currentTime + simDt;
        // Detect peak impact hitstop crossings
        for (const peak of HITSTOP_TIMESTAMPS) {
          if (!triggeredHitstops.has(peak) && currentTime < peak && nextTime >= peak) {
            triggeredHitstops.add(peak);
            hitstopRemainingSec = 0.052;
            break;
          }
        }
        currentTime = nextTime;
        if (currentTime >= STORY_DURATION) {
          currentTime = STORY_DURATION;
          playing = false;
          ended = true;
          audioEngine.setPlaying(false);
          hud.setPlayingState(false);
          hud.showEndScreen();
        }
      }
    }

    renderAtTime(started ? currentTime : evalTime, simDt, false);
  };

  requestAnimationFrame(renderLoop);

  if ('serviceWorker' in navigator && import.meta.env.PROD) {
    navigator.serviceWorker.register('./sw.js').catch(() => {
      // Optional offline caching
    });
  }
}

void bootstrap();
