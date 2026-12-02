import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import type { CameraShot } from '../story/StoryTypes';

export interface CameraEvalResult {
  dofFocus: number;
  dofBokeh: number;
}

function easeValue(u: number, mode: CameraShot['ease']): number {
  const c = Math.min(1, Math.max(0, u));
  if (mode === 'linear') return c;
  if (mode === 'easeOut') return 1 - Math.pow(1 - c, 3);
  if (mode === 'easeInOut') return c < 0.5 ? 4 * c * c * c : 1 - Math.pow(-2 * c + 2, 3) / 2;
  return c * c * (3 - 2 * c);
}

/**
 * Directs cinematic multi-angle camera choreography (long tracking takes, whip pans,
 * low-angle Stand reveals, bullet-time orbits, Dutch tilts, impact micro-shake)
 * with instant switching to interactive touch/mouse OrbitControls free-camera inspection.
 */
export class CameraDirector {
  public readonly camera: THREE.PerspectiveCamera;
  private readonly controls: OrbitControls;
  private freeMode = false;
  private readonly shots: readonly CameraShot[];
  private readonly lookTarget = new THREE.Vector3();

  constructor(
    domElement: HTMLElement,
    aspect: number,
    shots: readonly CameraShot[],
  ) {
    this.shots = shots;
    this.camera = new THREE.PerspectiveCamera(48, aspect, 0.15, 240);
    this.camera.position.set(0, 4.5, 16);

    this.controls = new OrbitControls(this.camera, domElement);
    this.controls.enableDamping = true;
    this.controls.dampingFactor = 0.08;
    this.controls.maxPolarAngle = Math.PI * 0.49;
    this.controls.minDistance = 2.5;
    this.controls.maxDistance = 42;
    this.controls.target.set(0, 1.8, 0);
    this.controls.enabled = false;
  }

  public isFreeCamera(): boolean {
    return this.freeMode;
  }

  public setFreeCamera(enabled: boolean): void {
    this.freeMode = enabled;
    this.controls.enabled = enabled;
    if (enabled) {
      this.controls.target.copy(this.lookTarget);
      this.controls.update();
    }
  }

  public update(t: number, extraShake = 0): CameraEvalResult {
    if (this.freeMode) {
      this.controls.update();
      return {
        dofFocus: this.camera.position.distanceTo(this.controls.target),
        dofBokeh: 0,
      };
    }

    // Find active camera shot
    let shot = this.shots[this.shots.length - 1]!;
    for (let i = 0; i < this.shots.length; i++) {
      const s = this.shots[i]!;
      if (t >= s.start && t < s.end) {
        shot = s;
        break;
      }
      if (i === 0 && t < s.start) {
        shot = s;
        break;
      }
    }

    const span = Math.max(0.001, shot.end - shot.start);
    const u = easeValue((t - shot.start) / span, shot.ease ?? 'smooth');

    const px = shot.posStart[0] + (shot.posEnd[0] - shot.posStart[0]) * u;
    const py = Math.max(0.45, shot.posStart[1] + (shot.posEnd[1] - shot.posStart[1]) * u);
    const pz = shot.posStart[2] + (shot.posEnd[2] - shot.posStart[2]) * u;

    const lx = shot.lookStart[0] + (shot.lookEnd[0] - shot.lookStart[0]) * u;
    const ly = shot.lookStart[1] + (shot.lookEnd[1] - shot.lookStart[1]) * u;
    const lz = shot.lookStart[2] + (shot.lookEnd[2] - shot.lookStart[2]) * u;

    // Impact micro-shake (deterministic procedural multi-frequency tremor)
    const shakeMag = (shot.shake ?? 0) + extraShake;
    const sx = shakeMag > 0.001 ? (Math.sin(t * 71.3) * 0.6 + Math.cos(t * 113.7) * 0.4) * shakeMag : 0;
    const sy = shakeMag > 0.001 ? (Math.cos(t * 63.1) * 0.6 + Math.sin(t * 97.9) * 0.4) * shakeMag : 0;

    this.camera.position.set(px + sx, Math.max(0.42, py + sy), pz);
    this.lookTarget.set(lx, ly, lz);
    this.camera.lookAt(this.lookTarget);

    // Dynamic cinema FOV
    const fov0 = shot.fovStart ?? 46;
    const fov1 = shot.fovEnd ?? fov0;
    const fov = fov0 + (fov1 - fov0) * u;
    if (Math.abs(this.camera.fov - fov) > 0.01) {
      this.camera.fov = fov;
      this.camera.updateProjectionMatrix();
    }

    // Dramatic JoJo Dutch-angle roll
    const roll0 = shot.rollStart ?? 0;
    const roll1 = shot.rollEnd ?? roll0;
    const roll = roll0 + (roll1 - roll0) * u;
    if (Math.abs(roll) > 0.0005) {
      this.camera.rotateZ(roll);
    }

    const focusDist = shot.dofFocus ?? this.camera.position.distanceTo(this.lookTarget);
    const bokeh = shot.dofBokeh ?? 0;

    return {
      dofFocus: focusDist,
      dofBokeh: bokeh,
    };
  }

  public dispose(): void {
    this.controls.dispose();
  }
}
