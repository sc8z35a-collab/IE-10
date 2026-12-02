import './style.css';
import * as THREE from 'three';
import { RendererManager, type QualityMode } from './engine/RendererManager';
import { EnvironmentSystem } from './engine/EnvironmentSystem';
import { VfxSystem } from './engine/VfxSystem';
import { ALL_CHARACTER_IDS, CHARACTER_CATALOG } from './voxel/CharacterCatalog';
import { buildCharacterRig, type CharacterRig } from './voxel/CharacterBuilder';
import { evaluateCharacterTrack, updateCharacterRig } from './animation/RigAnimator';
import { CameraDirector } from './animation/CameraDirector';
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

interface DebugCinemaHandle {
  ready: boolean;
  backend: 'WebGPU' | 'WebGL2';
  seekTo: (t: number) => void;
  pause: () => void;
  play: () => void;
  dismissTitle: () => void;
  setFreeCam: (enabled: boolean) => void;
  setLoopPaused: (paused: boolean) => void;
  renderAt: (t: number) => void;
  getState: () => {
    t: number;
    playing: boolean;
    backend: 'WebGPU' | 'WebGL2';
    fps: number;
    drsScale: number;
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
  const rendererMgr = new RendererManager(stage, (shadowSize) => {
    envSystem.setShadowResolution(shadowSize);
  });

  const aspect = (stage.clientWidth || window.innerWidth) / Math.max(1, stage.clientHeight || window.innerHeight);
  const cameraDirector = new CameraDirector(rendererMgr.renderer.domElement, aspect, CAMERA_SHOTS);

  // Build all 10 articulated high-density micro-voxel characters & all 10 voxel Stands
  const rigs = {} as Record<CharacterId, CharacterRig>;
  let totalVoxels = envSystem.village.totalVoxels;
  for (const id of ALL_CHARACTER_IDS) {
    const rig = buildCharacterRig(CHARACTER_CATALOG[id]);
    scene.add(rig.root);
    rigs[id] = rig;
    totalVoxels += rig.totalVoxels;
  }

  // Deterministic GPU-instanced VFX & 3D voxel onomatopoeia engine
  const vfxSystem = new VfxSystem(scene, VFX_EVENTS);
  const audioEngine = new SynthAudioEngine();

  let currentTime = 0;
  let playing = false;
  let started = false;
  let ended = false;
  let lastFrameMs = performance.now();

  const qualityCycle: QualityMode[] = ['ultra-drs', 'high-drs', 'fixed-ultra'];

  const hud = new CinemaHUD({
    onLaunch: (wantFullscreen) => {
      started = true;
      ended = false;
      playing = true;
      currentTime = 0;
      audioEngine.unlock();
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
        hud.hideEndScreen();
        audioEngine.onSeek(0);
      }
      audioEngine.setPlaying(playing);
      hud.setPlayingState(playing);
    },
    onSeek: (t) => {
      currentTime = Math.max(0, Math.min(STORY_DURATION, t));
      ended = currentTime >= STORY_DURATION;
      if (!ended) hud.hideEndScreen();
      audioEngine.onSeek(currentTime);
    },
    onReplay: () => {
      currentTime = 0;
      ended = false;
      playing = true;
      cameraDirector.setFreeCamera(false);
      hud.setFreeCamLabel(false);
      audioEngine.unlock();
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
    onToggleFreeCam: () => {
      const next = !cameraDirector.isFreeCamera();
      cameraDirector.setFreeCamera(next);
      return next;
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

  // Initialize WebGPU (with automatic WebGL2 fallback) + TSL RenderPipeline
  const backend = await rendererMgr.init(scene, cameraDirector.camera);
  hud.setBackendLabel(backend);

  // Responsive full-bleed resize observer (handles Android 16-17 rotation, split-screen, cutout changes)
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

  // Keyboard shortcuts for desktop inspection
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
    } else if (e.code === 'KeyF') {
      void hud.toggleFullscreen();
    }
  });

  let loopPaused = false;

  const renderAtTime = (evalTime: number, dt: number): void => {
    // 1. Update dynamic village environment, sky, lighting, and destructible terrain
    const env = envSystem.update(evalTime);

    // 2. Evaluate and animate all 10 characters & 10 articulated voxel Stands
    for (const id of ALL_CHARACTER_IDS) {
      const state = evaluateCharacterTrack(CHARACTER_TRACKS[id], evalTime);
      updateCharacterRig(rigs[id], state, evalTime, dt, scene);
    }

    // 3. Update GPU-instanced VFX, ambient particles & 3D voxel JoJo SFX
    vfxSystem.update(evalTime, env);

    // 4. Evaluate JoJo color grade & post-processing parameters
    const grade = evaluateVisualGrade(evalTime);

    // 5. Update cinematic camera (or OrbitControls free-camera)
    const camResult = cameraDirector.update(evalTime, grade.shockStrength * 0.25);

    // 6. Push uniforms to TSL RenderPipeline & render frame
    rendererMgr.updatePostGrade({
      bloomStrength: env.phase === 'apocalypse' ? 0.38 : env.phase === 'dawn' ? 0.3 : 0.28,
      dofFocus: camResult.dofFocus,
      dofBokeh: camResult.dofBokeh * 0.55,
      radialBlurWeight: grade.radialBlur * 0.65,
      chromaticStrength: grade.chromatic * 0.011,
      hueShift: grade.hueShift,
      saturationBoost: grade.saturation,
      flash: Math.min(0.24, Math.max(grade.flash * 0.38, env.lightningFlash * 0.14)),
      vignette: env.phase === 'apocalypse' ? 0.42 : 0.28,
      shockCenterX: grade.shockCenterX,
      shockCenterY: grade.shockCenterY,
      shockStrength: grade.shockStrength * 0.45,
      shockPhase: grade.shockPhase,
    });
    rendererMgr.render(scene, cameraDirector.camera);

    // 7. Update synchronized procedural audio & cinema HUD
    if (started) {
      audioEngine.update(evalTime, VFX_EVENTS);
      hud.update(evalTime, grade.speedlines, rendererMgr.getPerfSnapshot());
    }
  };

  // Expose deterministic inspection handle for visual verification
  window.__IE10_CINEMA__ = {
    ready: true,
    backend,
    seekTo: (t: number) => {
      currentTime = Math.max(0, Math.min(STORY_DURATION, t));
      ended = currentTime >= STORY_DURATION;
      if (!ended) hud.hideEndScreen();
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
      hud.setFreeCamLabel(enabled);
    },
    setLoopPaused: (paused: boolean) => {
      loopPaused = paused;
    },
    renderAt: (t: number) => {
      currentTime = Math.max(0, Math.min(STORY_DURATION, t));
      ended = currentTime >= STORY_DURATION;
      if (!ended) hud.hideEndScreen();
      // Step 3 tiny physics ticks so spring chains & afterimages settle cleanly
      renderAtTime(Math.max(0, currentTime - 0.032), 0.016);
      renderAtTime(Math.max(0, currentTime - 0.016), 0.016);
      renderAtTime(currentTime, 0.016);
    },
    getState: () => {
      const perf = rendererMgr.getPerfSnapshot();
      return {
        t: currentTime,
        playing,
        backend: perf.backend,
        fps: perf.fps,
        drsScale: perf.drsScale,
        characterCount: ALL_CHARACTER_IDS.length,
        totalVoxels,
      };
    },
  };

  // Main high-precision cinema render loop
  const renderLoop = (nowMs: number) => {
    requestAnimationFrame(renderLoop);
    if (loopPaused) return;

    const deltaMs = nowMs - lastFrameMs;
    lastFrameMs = nowMs;
    const dt = Math.min(0.05, Math.max(0.001, deltaMs / 1000));
    rendererMgr.recordFrameTiming(deltaMs);

    // Subtle animated title preview backdrop before launch
    const evalTime = started ? currentTime : (nowMs * 0.0005) % 14;

    if (started && playing && !ended) {
      currentTime += dt;
      if (currentTime >= STORY_DURATION) {
        currentTime = STORY_DURATION;
        playing = false;
        ended = true;
        audioEngine.setPlaying(false);
        hud.setPlayingState(false);
        hud.showEndScreen();
      }
    }

    renderAtTime(evalTime, dt);
  };

  requestAnimationFrame(renderLoop);

  // Register offline-first Service Worker cleanly
  if ('serviceWorker' in navigator && import.meta.env.PROD) {
    navigator.serviceWorker.register('./sw.js').catch(() => {
      // Optional offline caching
    });
  }
}

void bootstrap();
