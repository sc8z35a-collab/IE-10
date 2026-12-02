import * as THREE from 'three';
import { MeshStandardNodeMaterial, type ComputeNode, type WebGPURenderer } from 'three/webgpu';
import {
  Fn,
  If,
  cos,
  float,
  instancedArray,
  instanceIndex,
  length,
  max,
  mix,
  normalize,
  positionLocal,
  sin,
  uniform,
  vec3,
  vec4,
} from 'three/tsl';

export const WEBGPU_DEBRIS_COUNT = 16384;
export const WEBGL2_DEBRIS_COUNT = 1500;

export interface DebrisImpulse {
  origin: [number, number, number];
  strength: number;
  vortex: number;
  destruction: number;
}

export interface DebrisTelemetry {
  mode: 'WebGPU-Compute' | 'WebGL2-Instanced';
  maxCount: number;
  activeCount: number;
}

/**
 * Dual-path GPU Voxel Destruction Physics System (Idea 1 — Q1:A & Q2:A):
 * - WebGPU (POCO F7 Adreno 825 Chrome): runs a real TSL WGSL Compute Shader
 *   simulating 16,384 colliding micro-voxel fragments (gravity, floor bounce,
 *   radial Stand shockwaves, Memen's apocalyptic vortex, and molten heat glow)
 *   rendered in a single GPU draw call via MeshStandardNodeMaterial.
 * - WebGL2 fallback: runs an optimized 1,500-fragment GPU InstancedMesh
 *   simulation with identical gravity/bounce/vortex/molten visuals.
 * Both paths honor DRS thermal throttling (50% active scaling when DRS < 0.80).
 */
export class ComputeDebrisSystem {
  public readonly mode: 'WebGPU-Compute' | 'WebGL2-Instanced';
  public readonly maxCount: number;
  private activeFraction = 1.0;

  // WebGPU Compute path resources
  private readonly uDt = uniform(0.016);
  private readonly uTime = uniform(0.0);
  private readonly uDestruction = uniform(0.0);
  private readonly uShockOrigin = uniform(new THREE.Vector3(0, 1, -4));
  private readonly uShockStrength = uniform(0.0);
  private readonly uVortexStrength = uniform(0.0);
  private readonly uActiveLimit = uniform(WEBGPU_DEBRIS_COUNT);
  private computeUpdateNode: ComputeNode | null = null;
  private computeInitNode: ComputeNode | null = null;
  private webgpuMesh: THREE.InstancedMesh | null = null;
  private computeInitialized = false;

  // WebGL2 Instanced fallback resources
  private fallbackMesh: THREE.InstancedMesh | null = null;
  private fbPos: Float32Array | null = null;
  private fbVel: Float32Array | null = null;
  private fbHeat: Float32Array | null = null;
  private fbScale: Float32Array | null = null;
  private readonly dummy = new THREE.Object3D();
  private readonly colBase = new THREE.Color(0x45474f);
  private readonly colMolten = new THREE.Color(0xff5222);
  private readonly colTmp = new THREE.Color();

  constructor(scene: THREE.Scene, backend: 'WebGPU' | 'WebGL2') {
    if (backend === 'WebGPU') {
      this.mode = 'WebGPU-Compute';
      this.maxCount = WEBGPU_DEBRIS_COUNT;
      this.initWebGpuCompute(scene);
    } else {
      this.mode = 'WebGL2-Instanced';
      this.maxCount = WEBGL2_DEBRIS_COUNT;
      this.initWebGlFallback(scene);
    }
  }

  private initWebGpuCompute(scene: THREE.Scene): void {
    const count = WEBGPU_DEBRIS_COUNT;
    const posScaleBuf = instancedArray(count, 'vec4'); // xyz = world pos, w = scale
    const velHeatBuf = instancedArray(count, 'vec4'); // xyz = velocity, w = molten heat 0..1

    const initKernel = Fn(() => {
      const idx = float(instanceIndex);
      const a = idx.mul(2.399963);
      const r = float(2.5).add(sin(idx.mul(0.37)).abs().mul(16.0));
      const px = cos(a).mul(r);
      const pz = sin(a).mul(r);
      const sc = float(0.09).add(sin(idx.mul(1.91)).abs().mul(0.18));
      posScaleBuf.element(instanceIndex).assign(vec4(px, float(0.08), pz, sc));
      velHeatBuf.element(instanceIndex).assign(vec4(0.0, 0.0, 0.0, 0.0));
    });

    const updateKernel = Fn(() => {
      const idx = float(instanceIndex);
      const p = posScaleBuf.element(instanceIndex).toVar();
      const v = velHeatBuf.element(instanceIndex).toVar();

      const activeGate = idx.lessThan(this.uActiveLimit);
      const destActive = this.uDestruction.greaterThan(0.04);

      If(activeGate.and(destActive), () => {
        // Gravity + Memen apocalyptic anti-gravity vortex lift
        const dt = this.uDt;
        const grav = float(-14.5).add(this.uVortexStrength.mul(17.2));
        v.y.addAssign(grav.mul(dt));

        // Swirling tangential force around Memen's Sky Rift center (0, y, -4.5)
        If(this.uVortexStrength.greaterThan(0.05), () => {
          const toCenter = vec3(p.x, float(0.0), p.z.add(4.5));
          const rad = max(float(1.2), length(toCenter));
          const tangent = vec3(toCenter.z.negate(), float(0.0), toCenter.x).div(rad);
          v.x.addAssign(tangent.x.mul(this.uVortexStrength).mul(9.5).mul(dt));
          v.z.addAssign(tangent.z.mul(this.uVortexStrength).mul(9.5).mul(dt));
          v.y.addAssign(sin(this.uTime.mul(2.5).add(idx.mul(0.13))).mul(3.0).mul(dt));
        });

        // Radial shockwave explosion impulse from active Stand clashes / Cataclysm
        If(this.uShockStrength.greaterThan(0.05), () => {
          const delta = p.xyz.sub(this.uShockOrigin);
          const d = max(float(0.8), length(delta));
          const dir = normalize(delta);
          const falloff = float(1.0).div(float(1.0).add(d.mul(0.28)));
          const kick = this.uShockStrength.mul(falloff).mul(26.0).mul(dt);
          v.x.addAssign(dir.x.mul(kick));
          v.y.addAssign(max(float(0.35), dir.y).mul(kick).mul(1.35));
          v.z.addAssign(dir.z.mul(kick));
          v.w.assign(max(v.w, falloff.mul(this.uShockStrength)));
        });

        // Integrate position
        p.x.addAssign(v.x.mul(dt));
        p.y.addAssign(v.y.mul(dt));
        p.z.addAssign(v.z.mul(dt));

        // Courtyard floor collision + elastic bounce + surface friction
        If(p.y.lessThan(0.12), () => {
          p.y.assign(0.12);
          v.y.assign(v.y.abs().mul(0.46));
          v.x.mulAssign(0.84);
          v.z.mulAssign(0.84);
        });

        // Arena radial boundary recycle so debris stays dense in view
        const distXZ = length(vec3(p.x, float(0.0), p.z));
        If(distXZ.greaterThan(22.0).or(p.y.greaterThan(22.0)), () => {
          const a = idx.mul(2.399963).add(this.uTime);
          const rr = float(2.0).add(sin(idx.mul(0.73)).abs().mul(10.0));
          p.x.assign(cos(a).mul(rr));
          p.y.assign(0.2);
          p.z.assign(sin(a).mul(rr).sub(3.0));
          v.xyz.assign(vec3(0.0, 5.5, 0.0));
        });

        // Cool molten heat gradually
        v.w.assign(max(float(0.0), v.w.sub(dt.mul(0.32))));
      }).Else(() => {
        // Park gently under ground when undamaged
        p.y.assign(-3.0);
        v.xyz.assign(vec3(0.0, 0.0, 0.0));
        v.w.assign(0.0);
      });

      posScaleBuf.element(instanceIndex).assign(p);
      velHeatBuf.element(instanceIndex).assign(v);
    });

    this.computeInitNode = initKernel().compute(count);
    this.computeUpdateNode = updateKernel().compute(count);

    // Single-draw-call TSL NodeMaterial reading GPU storage buffers directly!
    const geo = new THREE.BoxGeometry(1, 1, 1);
    const mat = new MeshStandardNodeMaterial({
      roughness: 0.72,
      metalness: 0.22,
    });

    const pNode = posScaleBuf.element(instanceIndex);
    const vNode = velHeatBuf.element(instanceIndex);
    const rotAngle = this.uTime.mul(2.4).add(float(instanceIndex).mul(0.27));
    const c = cos(rotAngle);
    const s = sin(rotAngle);
    const scaledLocal = positionLocal.mul(pNode.w);
    const spunX = scaledLocal.x.mul(c).sub(scaledLocal.z.mul(s));
    const spunZ = scaledLocal.x.mul(s).add(scaledLocal.z.mul(c));
    mat.positionNode = vec3(spunX, scaledLocal.y, spunZ).add(pNode.xyz);

    const baseRock = vec3(0.27, 0.28, 0.32);
    const moltenCol = vec3(1.5, 0.38, 0.14);
    mat.colorNode = mix(baseRock, moltenCol, vNode.w);
    mat.emissiveNode = moltenCol.mul(vNode.w.mul(1.8));

    const mesh = new THREE.InstancedMesh(geo, mat, count);
    mesh.frustumCulled = false;
    mesh.castShadow = false;
    mesh.receiveShadow = true;
    scene.add(mesh);
    this.webgpuMesh = mesh;
  }

  private initWebGlFallback(scene: THREE.Scene): void {
    const count = WEBGL2_DEBRIS_COUNT;
    this.fbPos = new Float32Array(count * 3);
    this.fbVel = new Float32Array(count * 3);
    this.fbHeat = new Float32Array(count);
    this.fbScale = new Float32Array(count);

    for (let i = 0; i < count; i++) {
      const a = i * 2.399963;
      const r = 2.2 + Math.abs(Math.sin(i * 0.41)) * 15.5;
      this.fbPos[i * 3 + 0] = Math.cos(a) * r;
      this.fbPos[i * 3 + 1] = -3.0;
      this.fbPos[i * 3 + 2] = Math.sin(a) * r;
      this.fbScale[i] = 0.075 + Math.abs(Math.sin(i * 1.97)) * 0.12;
    }

    const geo = new THREE.BoxGeometry(1, 1, 1);
    const mat = new THREE.MeshStandardMaterial({
      roughness: 0.72,
      metalness: 0.2,
    });
    const mesh = new THREE.InstancedMesh(geo, mat, count);
    mesh.frustumCulled = false;
    mesh.castShadow = false;
    mesh.receiveShadow = true;
    for (let i = 0; i < count; i++) {
      mesh.setColorAt(i, this.colBase);
    }
    if (mesh.instanceColor) mesh.instanceColor.needsUpdate = true;
    scene.add(mesh);
    this.fallbackMesh = mesh;
  }

  public setThermalThrottle(throttled: boolean): void {
    this.activeFraction = throttled ? 0.5 : 1.0;
    this.uActiveLimit.value = Math.floor(this.maxCount * this.activeFraction);
    if (this.fallbackMesh) {
      this.fallbackMesh.count = Math.floor(this.maxCount * this.activeFraction);
    }
  }

  public reset(): void {
    this.computeInitialized = false;
    if (this.fbPos && this.fbVel && this.fbHeat) {
      for (let i = 0; i < this.maxCount; i++) {
        const a = i * 2.399963;
        const r = 2.2 + Math.abs(Math.sin(i * 0.41)) * 15.5;
        this.fbPos[i * 3 + 0] = Math.cos(a) * r;
        this.fbPos[i * 3 + 1] = 0.14;
        this.fbPos[i * 3 + 2] = Math.sin(a) * r - 2.0;
        this.fbVel[i * 3 + 0] = Math.cos(a) * 3.5;
        this.fbVel[i * 3 + 1] = 3.0 + (i % 7) * 1.1;
        this.fbVel[i * 3 + 2] = Math.sin(a) * 3.5;
        this.fbHeat[i] = 0.35;
      }
    }
  }

  public update(
    renderer: WebGPURenderer,
    t: number,
    dt: number,
    impulse: DebrisImpulse,
  ): void {
    const safeDt = Math.min(0.05, Math.max(0.001, dt));

    if (this.mode === 'WebGPU-Compute' && this.computeUpdateNode && this.computeInitNode) {
      if (!this.computeInitialized) {
        void renderer.compute(this.computeInitNode);
        this.computeInitialized = true;
      }
      this.uDt.value = safeDt;
      this.uTime.value = t;
      this.uDestruction.value = impulse.destruction;
      this.uShockOrigin.value.set(impulse.origin[0], impulse.origin[1], impulse.origin[2]);
      this.uShockStrength.value = impulse.strength;
      this.uVortexStrength.value = impulse.vortex;
      if (this.webgpuMesh) {
        this.webgpuMesh.visible = impulse.destruction > 0.04;
      }
      if (impulse.destruction > 0.04) {
        void renderer.compute(this.computeUpdateNode);
      }
      return;
    }

    // WebGL2 fallback instanced simulation
    if (!this.fallbackMesh || !this.fbPos || !this.fbVel || !this.fbHeat || !this.fbScale) return;

    if (impulse.destruction <= 0.04) {
      this.fallbackMesh.visible = false;
      return;
    }
    this.fallbackMesh.visible = true;

    const activeCount = Math.floor(this.maxCount * this.activeFraction);
    this.fallbackMesh.count = activeCount;
    const ox = impulse.origin[0];
    const oy = impulse.origin[1];
    const oz = impulse.origin[2];
    const grav = -14.5 + impulse.vortex * 16.8;

    for (let i = 0; i < activeCount; i++) {
      const i3 = i * 3;
      let px = this.fbPos[i3]!;
      let py = this.fbPos[i3 + 1]!;
      let pz = this.fbPos[i3 + 2]!;
      let vx = this.fbVel[i3]!;
      let vy = this.fbVel[i3 + 1]!;
      let vz = this.fbVel[i3 + 2]!;
      let heat = this.fbHeat[i]!;

      if (py < 0) {
        const a = i * 2.399963 + t * 0.2;
        const r = 2.0 + Math.abs(Math.sin(i * 0.43)) * 12.0;
        px = Math.cos(a) * r;
        py = 0.16 + (i % 5) * 0.25;
        pz = Math.sin(a) * r - 2.5;
        vx = Math.cos(a) * 3.2;
        vy = 2.8 + (i % 6) * 1.1;
        vz = Math.sin(a) * 3.2;
        heat = Math.min(0.65, impulse.vortex * 0.7 + impulse.strength * 0.6);
      }

      vy += grav * safeDt;

      if (impulse.vortex > 0.05) {
        const cz = pz + 4.5;
        const rad = Math.max(1.2, Math.hypot(px, cz));
        vx += (-cz / rad) * impulse.vortex * 8.5 * safeDt;
        vz += (px / rad) * impulse.vortex * 8.5 * safeDt;
        vy += Math.sin(t * 2.4 + i * 0.17) * 2.8 * safeDt;
      }

      if (impulse.strength > 0.05) {
        const dx = px - ox;
        const dy = py - oy;
        const dz = pz - oz;
        const dist = Math.max(0.8, Math.hypot(dx, dy, dz));
        const falloff = 1 / (1 + dist * 0.3);
        const kick = impulse.strength * falloff * 24.0 * safeDt;
        vx += (dx / dist) * kick;
        vy += Math.max(0.35, dy / dist) * kick * 1.3;
        vz += (dz / dist) * kick;
        heat = Math.max(heat, falloff * impulse.strength);
      }

      px += vx * safeDt;
      py += vy * safeDt;
      pz += vz * safeDt;

      if (py < 0.12) {
        py = 0.12;
        vy = Math.abs(vy) * 0.46;
        vx *= 0.84;
        vz *= 0.84;
      }

      if (Math.hypot(px, pz) > 22 || py > 22) {
        const a = i * 2.399963 + t;
        const r = 2.0 + Math.abs(Math.sin(i * 0.73)) * 10.0;
        px = Math.cos(a) * r;
        py = 0.2;
        pz = Math.sin(a) * r - 3.0;
        vx = 0;
        vy = 5.2;
        vz = 0;
      }

      heat = Math.max(0, heat - safeDt * 0.32);

      this.fbPos[i3] = px;
      this.fbPos[i3 + 1] = py;
      this.fbPos[i3 + 2] = pz;
      this.fbVel[i3] = vx;
      this.fbVel[i3 + 1] = vy;
      this.fbVel[i3 + 2] = vz;
      this.fbHeat[i] = heat;

      const sc = this.fbScale[i]! * Math.min(1.3, 0.55 + impulse.destruction * 0.8);
      this.dummy.position.set(px, py, pz);
      this.dummy.rotation.set(t * 2.1 + i, t * 1.8 + i * 0.3, 0);
      this.dummy.scale.setScalar(sc);
      this.dummy.updateMatrix();
      this.fallbackMesh.setMatrixAt(i, this.dummy.matrix);

      this.colTmp.copy(this.colBase).lerp(this.colMolten, Math.min(1, heat * 1.3));
      this.fallbackMesh.setColorAt(i, this.colTmp);
    }

    this.fallbackMesh.instanceMatrix.needsUpdate = true;
    if (this.fallbackMesh.instanceColor) {
      this.fallbackMesh.instanceColor.needsUpdate = true;
    }
  }

  public getTelemetry(): DebrisTelemetry {
    return {
      mode: this.mode,
      maxCount: this.maxCount,
      activeCount: Math.floor(this.maxCount * this.activeFraction),
    };
  }
}
