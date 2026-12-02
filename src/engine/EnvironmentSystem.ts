import * as THREE from 'three';
import { buildVillageScene, type VillageSceneAssets } from '../voxel/VillageBuilder';
import type { EnvironmentState } from '../story/StoryTypes';

function lerpColorHex(a: number, b: number, t: number, out: THREE.Color): THREE.Color {
  out.setHex(a);
  tempColB.setHex(b);
  return out.lerp(tempColB, Math.min(1, Math.max(0, t)));
}

const tempColA = new THREE.Color();
const tempColB = new THREE.Color();

/**
 * Manages the village outskirts environment, dynamic sky gradient dome,
 * directional shadow sun + rim/fill hemisphere lights, exponential fog,
 * lantern flicker, lightning strikes, volumetric god-rays, and Memen's
 * cataclysmic anti-gravity terrain destruction.
 */
export class EnvironmentSystem {
  public readonly village: VillageSceneAssets;
  public readonly sunLight: THREE.DirectionalLight;
  public readonly rimLight: THREE.DirectionalLight;
  public readonly hemiLight: THREE.HemisphereLight;
  public readonly lightningLight: THREE.DirectionalLight;
  private readonly fog: THREE.FogExp2;
  private readonly skyMesh: THREE.Mesh;
  private readonly skyCanvas: HTMLCanvasElement;
  private readonly skyTex: THREE.CanvasTexture;
  private lastSkyKey = '';

  constructor(scene: THREE.Scene) {
    this.village = buildVillageScene();
    scene.add(this.village.root);

    // Exponential atmospheric mist
    this.fog = new THREE.FogExp2(0x281b22, 0.017);
    scene.fog = this.fog;

    // Procedural dynamic sky dome (canvas gradient texture updated smoothly per phase)
    this.skyCanvas = document.createElement('canvas');
    this.skyCanvas.width = 4;
    this.skyCanvas.height = 128;
    this.skyTex = new THREE.CanvasTexture(this.skyCanvas);
    this.skyTex.colorSpace = THREE.SRGBColorSpace;
    this.paintSkyGradient(0x16142c, 0xc75a3a, 0x2a1822);

    this.skyMesh = new THREE.Mesh(
      new THREE.SphereGeometry(140, 24, 16),
      new THREE.MeshBasicMaterial({
        map: this.skyTex,
        side: THREE.BackSide,
        depthWrite: false,
        fog: false,
      }),
    );
    scene.add(this.skyMesh);

    // Primary shadow-casting sunlight positioned at front-3/4 for crisp sculpted voxel faces & AO
    this.sunLight = new THREE.DirectionalLight(0xffb473, 3.6);
    this.sunLight.position.set(18, 25, 16);
    this.sunLight.castShadow = true;
    this.sunLight.shadow.mapSize.set(2048, 2048);
    this.sunLight.shadow.camera.near = 2;
    this.sunLight.shadow.camera.far = 95;
    const d = 26;
    this.sunLight.shadow.camera.left = -d;
    this.sunLight.shadow.camera.right = d;
    this.sunLight.shadow.camera.top = d;
    this.sunLight.shadow.camera.bottom = -d;
    this.sunLight.shadow.bias = -0.0005;
    this.sunLight.shadow.normalBias = 0.03;
    scene.add(this.sunLight);

    // Anime/JoJo dramatic counter rim light (separates dark voxel silhouettes crisply!)
    this.rimLight = new THREE.DirectionalLight(0x78c8ff, 1.85);
    this.rimLight.position.set(-20, 15, -18);
    scene.add(this.rimLight);

    // Hemisphere ambient sky/ground bounce (ensures dark coats/hair retain rich micro-voxel detail)
    this.hemiLight = new THREE.HemisphereLight(0x96a6d6, 0x3b302a, 1.25);
    scene.add(this.hemiLight);

    // Storm & cataclysm flash directional burst
    this.lightningLight = new THREE.DirectionalLight(0xd8ecff, 0);
    this.lightningLight.position.set(-10, 35, 10);
    scene.add(this.lightningLight);
  }

  public setShadowResolution(size: number): void {
    if (this.sunLight.shadow.mapSize.x !== size) {
      this.sunLight.shadow.mapSize.set(size, size);
      if (this.sunLight.shadow.map) {
        this.sunLight.shadow.map.dispose();
        this.sunLight.shadow.map = null;
      }
    }
  }

  private paintSkyGradient(topHex: number, horizonHex: number, bottomHex: number): void {
    const key = `${topHex.toString(16)}_${horizonHex.toString(16)}_${bottomHex.toString(16)}`;
    if (key === this.lastSkyKey) return;
    this.lastSkyKey = key;

    const ctx = this.skyCanvas.getContext('2d');
    if (!ctx) return;
    const grd = ctx.createLinearGradient(0, 0, 0, 128);
    grd.addColorStop(0.0, `#${topHex.toString(16).padStart(6, '0')}`);
    grd.addColorStop(0.42, `#${horizonHex.toString(16).padStart(6, '0')}`);
    grd.addColorStop(0.56, `#${bottomHex.toString(16).padStart(6, '0')}`);
    grd.addColorStop(1.0, '#09090d');
    ctx.fillStyle = grd;
    ctx.fillRect(0, 0, 4, 128);
    this.skyTex.needsUpdate = true;
  }

  /**
   * Computes deterministic environment atmosphere for any playback timestamp t in [0, 360].
   */
  public evaluateEnvironment(t: number): EnvironmentState {
    if (t < 60) {
      const u = t / 60;
      return {
        phase: 'dusk',
        skyTop: lerpColorHex(0x1f284d, 0x161933, u, tempColA).getHex(),
        skyHorizon: lerpColorHex(0xe07a45, 0x8a3742, u, tempColA).getHex(),
        fogColor: lerpColorHex(0x452d30, 0x262030, u, tempColA).getHex(),
        fogDensity: 0.011 + u * 0.004,
        sunColor: lerpColorHex(0xffb56e, 0xe86c54, u, tempColA).getHex(),
        sunIntensity: 3.7 - u * 0.5,
        sunDir: [18 - u * 4, 24 - u * 4, 16],
        ambientColor: 0x9aa3cf,
        ambientIntensity: 1.28 - u * 0.12,
        destructionLevel: 0,
        skyRiftIntensity: 0,
        lightningFlash: 0,
        godRayIntensity: 0.78 - u * 0.25,
      };
    }

    if (t < 210) {
      const u = (t - 60) / 150;
      const pulseA = Math.max(0, Math.sin(t * 2.1) * Math.sin(t * 7.3) - 0.86) * 4.5;
      const drillDestruction = t > 142 ? Math.min(0.24, ((t - 142) / 30) * 0.24) : 0;
      return {
        phase: 'storm',
        skyTop: lerpColorHex(0x161a33, 0x101726, u, tempColA).getHex(),
        skyHorizon: lerpColorHex(0x573445, 0x293d54, u, tempColA).getHex(),
        fogColor: lerpColorHex(0x242030, 0x1a2430, u, tempColA).getHex(),
        fogDensity: 0.015 + Math.sin(u * Math.PI) * 0.003,
        sunColor: lerpColorHex(0x9fc2f0, 0x8cc2f5, u, tempColA).getHex(),
        sunIntensity: 2.95,
        sunDir: [15, 26, 15],
        ambientColor: 0x839cc4,
        ambientIntensity: 1.18,
        destructionLevel: drillDestruction,
        skyRiftIntensity: 0,
        lightningFlash: Math.min(1, pulseA),
        godRayIntensity: 0.18,
      };
    }

    if (t < 318) {
      const u = (t - 210) / 108;
      const ramp = Math.min(1, (t - 210) / 18);
      const pulse = Math.max(0, Math.sin(t * 3.7) * Math.cos(t * 9.1) - 0.85) * 4.0;
      return {
        phase: 'apocalypse',
        skyTop: lerpColorHex(0x121524, 0x240910, ramp, tempColA).getHex(),
        skyHorizon: lerpColorHex(0x471a24, 0xa8281c, ramp, tempColA).getHex(),
        fogColor: lerpColorHex(0x211921, 0x331216, ramp, tempColA).getHex(),
        fogDensity: 0.013 + ramp * 0.003,
        sunColor: lerpColorHex(0xe87354, 0xff6b45, ramp, tempColA).getHex(),
        sunIntensity: 3.2 + ramp * 0.4,
        sunDir: [12, 28, 16],
        ambientColor: 0xba6660,
        ambientIntensity: 1.22,
        destructionLevel: Math.min(1, 0.24 + u * 0.95),
        skyRiftIntensity: ramp,
        lightningFlash: Math.min(1, pulse),
        godRayIntensity: 0.28,
      };
    }

    const u = Math.min(1, (t - 318) / 36);
    const smooth = u * u * (3 - 2 * u);
    return {
      phase: 'dawn',
      skyTop: lerpColorHex(0x240910, 0x285ba3, smooth, tempColA).getHex(),
      skyHorizon: lerpColorHex(0xa8281c, 0xffcf82, smooth, tempColA).getHex(),
      fogColor: lerpColorHex(0x331216, 0x73635d, smooth, tempColA).getHex(),
      fogDensity: 0.016 - smooth * 0.007,
      sunColor: lerpColorHex(0xff724a, 0xffe4ad, smooth, tempColA).getHex(),
      sunIntensity: 3.4 + smooth * 0.8,
      sunDir: [-14 + smooth * 28, 15 + smooth * 12, 16],
      ambientColor: lerpColorHex(0xba6660, 0xb0cff0, smooth, tempColA).getHex(),
      ambientIntensity: 1.18 + smooth * 0.32,
      destructionLevel: Math.max(0.18, 1.0 - smooth * 0.82),
      skyRiftIntensity: Math.max(0, 1.0 - smooth * 1.4),
      lightningFlash: 0,
      godRayIntensity: 0.35 + smooth * 0.72,
    };
  }

  public update(t: number): EnvironmentState {
    const env = this.evaluateEnvironment(t);

    this.paintSkyGradient(env.skyTop, env.skyHorizon, env.fogColor);
    this.fog.color.setHex(env.fogColor);
    this.fog.density = env.fogDensity;

    this.sunLight.color.setHex(env.sunColor);
    this.sunLight.intensity = env.sunIntensity;
    this.sunLight.position.set(env.sunDir[0], env.sunDir[1], env.sunDir[2]);

    this.hemiLight.color.setHex(env.ambientColor);
    this.hemiLight.intensity = env.ambientIntensity;

    // Dramatic rim color matches phase
    this.rimLight.color.setHex(
      env.phase === 'apocalypse' ? 0xffb357 : env.phase === 'dawn' ? 0x9edcff : 0x75c3ff,
    );
    this.rimLight.intensity = env.phase === 'apocalypse' ? 2.1 : 1.7;

    // Lightning flash (controlled, never whites out frame)
    this.lightningLight.intensity = env.lightningFlash * 3.0;

    // Warm flickering stone lanterns
    for (let i = 0; i < this.village.lanternLights.length; i++) {
      const l = this.village.lanternLights[i]!;
      const flicker = Math.sin(t * 9.5 + i * 2.3) * 0.35 + Math.cos(t * 17.2 + i) * 0.2;
      l.intensity = (env.phase === 'dawn' ? 2.6 : 5.2) + flicker;
    }

    // Molten fissures glowing intensity
    const fisMat = this.village.fissureMesh.material as THREE.MeshBasicMaterial;
    fisMat.opacity = Math.max(0, (env.destructionLevel - 0.18) * 0.92);
    this.village.fissureMesh.rotation.z = t * 0.04;

    // Sky Rift overhead rotation & pulsing scale
    if (env.skyRiftIntensity > 0.01) {
      this.village.skyRiftGroup.visible = true;
      const sc = 0.2 + env.skyRiftIntensity * 1.15 + Math.sin(t * 4.2) * 0.05;
      this.village.skyRiftGroup.scale.setScalar(sc);
      this.village.skyRiftGroup.rotation.y = t * 0.45;
    } else {
      this.village.skyRiftGroup.visible = false;
    }

    // Volumetric God-Ray shafts
    this.village.godRaysGroup.visible = env.godRayIntensity > 0.05;
    for (let i = 0; i < this.village.godRaysGroup.children.length; i++) {
      const mesh = this.village.godRaysGroup.children[i] as THREE.Mesh;
      const mat = mesh.material as THREE.MeshBasicMaterial;
      mat.opacity = 0.14 * env.godRayIntensity * (0.85 + 0.15 * Math.sin(t * 0.9 + i));
      if (env.phase === 'apocalypse') {
        mat.color.setRGB(1.3, 0.35, 0.2);
      } else if (env.phase === 'dawn') {
        mat.color.setRGB(1.35, 1.12, 0.72);
      } else {
        mat.color.setRGB(1.2, 0.76, 0.45);
      }
    }

    // Cedar trees sway in storm & cataclysm shockwaves
    const windStrength = env.phase === 'apocalypse' ? 0.075 : env.phase === 'storm' ? 0.045 : 0.015;
    for (let i = 0; i < this.village.trees.length; i++) {
      const tree = this.village.trees[i]!;
      tree.rotation.z = Math.sin(t * 2.4 + i * 0.9) * windStrength;
      tree.rotation.x = Math.cos(t * 1.9 + i * 1.3) * windStrength * 0.6;
    }

    // Anti-gravity destructible voxel terrain slabs
    for (let i = 0; i < this.village.destructibleChunks.length; i++) {
      const c = this.village.destructibleChunks[i]!;
      const progress = Math.min(1, Math.max(0, (env.destructionLevel - c.threshold) / 0.32));
      const smooth = progress * progress * (3 - 2 * progress);
      if (smooth <= 0.001) {
        c.mesh.position.copy(c.restPos);
        c.mesh.rotation.copy(c.restRot);
      } else {
        c.mesh.position.lerpVectors(c.restPos, c.liftPos, smooth);
        c.mesh.position.y += Math.sin(t * 1.6 + i) * 0.55 * smooth;
        c.mesh.rotation.set(
          c.restRot.x + c.spinAxis.x * t * c.spinSpeed * smooth,
          c.restRot.y + c.spinAxis.y * t * c.spinSpeed * smooth,
          c.restRot.z + c.spinAxis.z * t * c.spinSpeed * smooth,
        );
      }
    }

    return env;
  }
}
