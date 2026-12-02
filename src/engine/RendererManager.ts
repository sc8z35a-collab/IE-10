import * as THREE from 'three';
import { PMREMGenerator, RenderPipeline, WebGPURenderer, type Node } from 'three/webgpu';
import {
  clamp,
  float,
  hue,
  length,
  mix,
  pass,
  saturation,
  screenUV,
  sin,
  smoothstep,
  uniform,
  vec2,
  vec3,
  vec4,
} from 'three/tsl';
import { bloom } from 'three/addons/tsl/display/BloomNode.js';
import { chromaticAberration } from 'three/addons/tsl/display/ChromaticAberrationNode.js';
import { dof } from 'three/addons/tsl/display/DepthOfFieldNode.js';
import { ao } from 'three/addons/tsl/display/GTAONode.js';
import { radialBlur } from 'three/addons/tsl/display/radialBlur.js';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';

export type QualityMode = 'ultra-drs' | 'high-drs' | 'fixed-ultra';

export interface PostGradeParams {
  bloomStrength: number;
  dofFocus: number;
  dofBokeh: number;
  radialBlurWeight: number;
  chromaticStrength: number;
  hueShift: number;
  saturationBoost: number;
  flash: number;
  vignette: number;
  shockCenterX: number;
  shockCenterY: number;
  shockStrength: number;
  shockPhase: number;
}

export interface PerfSnapshot {
  backend: 'WebGPU' | 'WebGL2';
  fps: number;
  drsScale: number;
  qualityMode: QualityMode;
  targetFps: 60 | 120;
  thermalThrottled: boolean;
  gtaoEnabled: boolean;
}

/**
 * Manages Three.js r187 WebGPURenderer (WebGPU primary with automatic WebGL2 fallback),
 * TSL RenderPipeline cinematic post-processing (Half-res GTAO, HDR Bloom, DoF,
 * Radial Blur, Chromatic Aberration, JoJo Hue-Shift, Shockwave Pulse, Vignette, ACES Filmic),
 * and Dynamic Resolution Scaling (DRS) with adaptive thermal throttling for POCO F7.
 */
export class RendererManager {
  public readonly renderer: WebGPURenderer;
  public backendName: 'WebGPU' | 'WebGL2' = 'WebGL2';
  private renderPipeline: RenderPipeline | null = null;
  private pmremGenerator: PMREMGenerator | null = null;
  private aoNode: ReturnType<typeof ao> | null = null;

  // Dynamic TSL post-processing uniforms
  private readonly uBloomStrength = uniform(0.32);
  private readonly uAoBlend = uniform(0.52);
  private readonly uDofFocus = uniform(12.0);
  private readonly uDofFocalLength = uniform(2.4);
  private readonly uDofBokeh = uniform(0.0);
  private readonly uRadialMix = uniform(0.0);
  private readonly uChromatic = uniform(0.0);
  private readonly uHueShift = uniform(0.0);
  private readonly uSaturation = uniform(1.1);
  private readonly uFlash = uniform(0.0);
  private readonly uVignette = uniform(0.32);
  private readonly uShockCenter = uniform(new THREE.Vector2(0.5, 0.5));
  private readonly uShockStrength = uniform(0.0);
  private readonly uShockPhase = uniform(0.0);

  // DRS / Performance / Thermal state
  public qualityMode: QualityMode = 'ultra-drs';
  public targetFps: 60 | 120 = 60;
  private drsScale = 1.0;
  private thermalThrottled = false;
  private emaFrameMs = 16.6;
  private fps = 60;
  private framesSinceDrsCheck = 0;
  private container: HTMLElement;
  private onShadowResChange?: (size: number) => void;
  private onThermalThrottle?: (throttled: boolean) => void;

  constructor(
    container: HTMLElement,
    onShadowResChange?: (size: number) => void,
    onThermalThrottle?: (throttled: boolean) => void,
  ) {
    this.container = container;
    this.onShadowResChange = onShadowResChange;
    this.onThermalThrottle = onThermalThrottle;

    this.renderer = new WebGPURenderer({
      antialias: true,
      powerPreference: 'high-performance',
      alpha: false,
    });
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    this.renderer.toneMappingExposure = 1.02;
    this.renderer.shadowMap.enabled = true;
    this.renderer.shadowMap.type = THREE.PCFShadowMap;
    this.renderer.setSize(container.clientWidth || window.innerWidth, container.clientHeight || window.innerHeight);
    this.applyPixelRatio();

    container.appendChild(this.renderer.domElement);
  }

  public async init(scene: THREE.Scene, camera: THREE.PerspectiveCamera): Promise<'WebGPU' | 'WebGL2'> {
    await this.renderer.init();

    const backend = this.renderer.backend as { isWebGPUBackend?: boolean } | undefined;
    this.backendName = backend?.isWebGPUBackend ? 'WebGPU' : 'WebGL2';

    // WebGPU-native procedural PBR IBL reflection map (zero legacy ShaderMaterial errors!)
    try {
      this.pmremGenerator = new PMREMGenerator(this.renderer);
      const envRT = this.pmremGenerator.fromScene(new RoomEnvironment(), 0.04);
      scene.environment = envRT.texture;
      scene.environmentIntensity = 0.62;
    } catch {
      scene.environmentIntensity = 0.0;
    }

    this.buildPostPipeline(scene, camera);
    return this.backendName;
  }

  private buildPostPipeline(scene: THREE.Scene, camera: THREE.PerspectiveCamera): void {
    const asVec4 = (node: unknown): Node<'vec4'> => node as Node<'vec4'>;

    const scenePass = pass(scene, camera);
    const scenePassColor = asVec4(scenePass.getTextureNode('output'));
    const scenePassDepth = scenePass.getTextureNode('depth');
    const scenePassViewZ = scenePass.getViewZNode();

    // 1. Half-resolution Screen-Space Ambient Occlusion (GTAONode — Q5:A)
    // Passing null normalNode reconstructs normals directly from depth (zero extra MRT overhead!)
    const aoPass = ao(scenePassDepth, null as unknown as Node, camera);
    aoPass.resolutionScale = 0.5;
    aoPass.radius.value = 0.55;
    aoPass.thickness.value = 1.15;
    aoPass.scale.value = 1.1;
    aoPass.samples.value = 8;
    this.aoNode = aoPass;

    const aoFactor = mix(float(1.0), aoPass.getTextureNode().r, this.uAoBlend);
    const aoColor = vec4(scenePassColor.rgb.mul(aoFactor), scenePassColor.a);

    // 2. Depth of Field (subtle cinema bokeh on close-ups)
    const dofColor = asVec4(
      dof(aoColor, scenePassViewZ, this.uDofFocus, this.uDofFocalLength, this.uDofBokeh),
    );
    const dofFactor = clamp(this.uDofBokeh.mul(0.55), float(0.0), float(0.7));
    const focusedColor = mix(aoColor, dofColor, dofFactor);

    // 3. Film-calibrated Selective HDR Bloom (crisp neon halos without blowing out faces)
    const bloomPass = asVec4(bloom(scenePassColor, this.uBloomStrength, 0.42, 1.35));
    const bloomed = focusedColor.add(bloomPass);

    // 4. Super-speed Radial Blur blend
    const radColor = asVec4(
      radialBlur(scenePassColor, {
        center: vec2(0.5, 0.5),
        weight: float(0.32),
        decay: float(0.92),
        count: float(8),
        exposure: float(0.95),
      }),
    );
    const afterRadial = mix(bloomed, radColor.add(bloomPass.mul(0.65)), this.uRadialMix);

    // 5. Dynamic Impact Chromatic Aberration
    const caColor = asVec4(
      chromaticAberration(afterRadial, this.uChromatic, vec2(0.5, 0.5), float(1.08)),
    );
    const afterCA = mix(afterRadial, caColor, clamp(this.uChromatic.mul(2.5), float(0.0), float(1.0)));

    // 6. JoJo Palette Hue-Shift + Saturation Boost
    const shiftedRgb = saturation(hue(afterCA.rgb, this.uHueShift), this.uSaturation);

    // 7. Screen-space Shockwave Luminance Ripple
    const distFromShock = length(screenUV.sub(this.uShockCenter));
    const ringWave = sin(distFromShock.sub(this.uShockPhase).mul(38.0));
    const ringBand = smoothstep(float(0.18), float(0.0), distFromShock.sub(this.uShockPhase).abs());
    const shockGlow = clamp(ringWave.mul(0.5).add(0.5), float(0.0), float(1.0))
      .mul(ringBand)
      .mul(this.uShockStrength);
    const afterShock = shiftedRgb.add(vec3(1.1, 0.72, 0.35).mul(shockGlow));

    // 8. Cinema Lens Vignette & Impact Hit-Flash
    const vigDist = length(screenUV.sub(vec2(0.5, 0.5)));
    const vig = float(1.0).sub(smoothstep(float(0.38), float(0.92), vigDist).mul(this.uVignette));
    const vignetted = afterShock.mul(vig);
    const finalRgb = mix(vignetted, vec3(1.0, 0.96, 0.9), clamp(this.uFlash, float(0.0), float(0.85)));

    this.renderPipeline = new RenderPipeline(this.renderer, vec4(finalRgb, float(1.0)));
  }

  public setQualityMode(mode: QualityMode): void {
    this.qualityMode = mode;
    if (mode === 'fixed-ultra') {
      this.drsScale = 1.0;
      this.applyThermalState(false);
      this.onShadowResChange?.(2048);
    } else if (mode === 'ultra-drs') {
      this.drsScale = 1.0;
      this.applyThermalState(false);
      this.onShadowResChange?.(2048);
    } else {
      this.drsScale = 0.85;
      this.applyThermalState(false);
      this.onShadowResChange?.(1024);
    }
    this.applyPixelRatio();
  }

  private applyThermalState(throttled: boolean): void {
    if (this.thermalThrottled === throttled) return;
    this.thermalThrottled = throttled;
    if (this.aoNode) {
      // Scale AO render resolution & blend smoothly without triggering mid-playback shader recompilation
      this.aoNode.resolutionScale = throttled ? 0.35 : 0.5;
    }
    this.uAoBlend.value = throttled ? 0.28 : 0.52;
    this.onThermalThrottle?.(throttled);
  }

  public setTargetFps(fps: 60 | 120): void {
    this.targetFps = fps;
  }

  private getBaseDpr(): number {
    const raw = window.devicePixelRatio || 1;
    if (this.qualityMode === 'fixed-ultra') return Math.min(raw, 2.5);
    if (this.qualityMode === 'ultra-drs') return Math.min(raw, 2.2);
    return Math.min(raw, 1.65);
  }

  private applyPixelRatio(): void {
    const effective = Math.max(0.75, this.getBaseDpr() * this.drsScale);
    this.renderer.setPixelRatio(effective);
  }

  public resize(width: number, height: number, camera: THREE.PerspectiveCamera): void {
    const w = Math.max(1, width);
    const h = Math.max(1, height);
    camera.aspect = w / h;
    camera.updateProjectionMatrix();
    this.renderer.setSize(w, h, false);
    this.applyPixelRatio();
  }

  public updatePostGrade(params: PostGradeParams): void {
    const allowHeavyFx = this.qualityMode !== 'high-drs' || this.drsScale > 0.78;
    this.uBloomStrength.value = params.bloomStrength;
    this.uDofFocus.value = params.dofFocus;
    this.uDofBokeh.value = allowHeavyFx ? params.dofBokeh : 0;
    this.uRadialMix.value = allowHeavyFx ? params.radialBlurWeight : params.radialBlurWeight * 0.45;
    this.uChromatic.value = params.chromaticStrength;
    this.uHueShift.value = params.hueShift;
    this.uSaturation.value = params.saturationBoost;
    this.uFlash.value = params.flash;
    this.uVignette.value = params.vignette;
    this.uShockCenter.value.set(params.shockCenterX, params.shockCenterY);
    this.uShockStrength.value = params.shockStrength;
    this.uShockPhase.value = params.shockPhase;
  }

  public recordFrameTiming(deltaMs: number): void {
    const clamped = Math.min(120, Math.max(2, deltaMs));
    this.emaFrameMs = this.emaFrameMs * 0.9 + clamped * 0.1;
    this.fps = Math.round(1000 / Math.max(1, this.emaFrameMs));

    if (this.qualityMode === 'fixed-ultra') return;

    this.framesSinceDrsCheck++;
    if (this.framesSinceDrsCheck < 30) return;
    this.framesSinceDrsCheck = 0;

    const budgetMs = 1000 / this.targetFps;
    if (this.emaFrameMs > budgetMs * 1.18 && this.drsScale > 0.65) {
      this.drsScale = Math.max(0.65, Number((this.drsScale - 0.08).toFixed(2)));
      this.applyPixelRatio();
      if (this.drsScale < 0.8) {
        this.applyThermalState(true);
        this.onShadowResChange?.(1024);
      }
    } else if (this.emaFrameMs < budgetMs * 0.85 && this.drsScale < 1.0) {
      this.drsScale = Math.min(1.0, Number((this.drsScale + 0.05).toFixed(2)));
      this.applyPixelRatio();
      if (this.drsScale >= 0.86) {
        this.applyThermalState(false);
        if (this.qualityMode === 'ultra-drs') {
          this.onShadowResChange?.(2048);
        }
      }
    }
  }

  public render(scene: THREE.Scene, camera: THREE.PerspectiveCamera): void {
    if (this.renderPipeline) {
      this.renderPipeline.render();
    } else {
      this.renderer.render(scene, camera);
    }
  }

  public getPerfSnapshot(): PerfSnapshot {
    return {
      backend: this.backendName,
      fps: this.fps,
      drsScale: this.drsScale,
      qualityMode: this.qualityMode,
      targetFps: this.targetFps,
      thermalThrottled: this.thermalThrottled,
      gtaoEnabled: this.aoNode !== null,
    };
  }

  public dispose(): void {
    this.renderPipeline?.dispose();
    this.pmremGenerator?.dispose();
    this.renderer.dispose();
    if (this.renderer.domElement.parentNode === this.container) {
      this.container.removeChild(this.renderer.domElement);
    }
  }
}

