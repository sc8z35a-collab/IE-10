import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import type { CameraShot, CharacterId } from '../story/StoryTypes';
import type { CharacterRig } from '../voxel/CharacterBuilder';

export type CameraMode = 'cinematic' | 'standCam' | 'free';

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

const tempFwd = new THREE.Vector3();
const tempRight = new THREE.Vector3();
const desiredPos = new THREE.Vector3();
const desiredLook = new THREE.Vector3();

/**
 * Directs three seamless camera modes (Q3:A):
 * 1. 'cinematic': 360s multi-angle director shots (dynamic FOV, Dutch roll, micro-shake)
 * 2. 'standCam': Interactive over-the-Stand-shoulder chase camera locked to any of the
 *    10 characters with smooth damping and touch/mouse drag angle offset
 * 3. 'free': Full 360-degree touch/mouse OrbitControls inspection mode
 */
export class CameraDirector {
  public readonly camera: THREE.PerspectiveCamera;
  private readonly controls: OrbitControls;
  private mode: CameraMode = 'cinematic';
  private standTarget: CharacterId | null = null;
  private standYawOffset = 0;
  private standPitchOffset = 0.14;
  private draggingStandCam = false;
  private lastPointerX = 0;
  private lastPointerY = 0;
  private readonly shots: readonly CameraShot[];
  private readonly lookTarget = new THREE.Vector3();
  private readonly domElement: HTMLElement;

  constructor(
    domElement: HTMLElement,
    aspect: number,
    shots: readonly CameraShot[],
  ) {
    this.domElement = domElement;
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

    // Touch / Mouse drag angle fine-tuning while in Stand-Cam mode
    domElement.addEventListener('pointerdown', this.onPointerDown);
    window.addEventListener('pointermove', this.onPointerMove);
    window.addEventListener('pointerup', this.onPointerUp);
  }

  private readonly onPointerDown = (e: PointerEvent): void => {
    if (this.mode !== 'standCam') return;
    this.draggingStandCam = true;
    this.lastPointerX = e.clientX;
    this.lastPointerY = e.clientY;
  };

  private readonly onPointerMove = (e: PointerEvent): void => {
    if (!this.draggingStandCam || this.mode !== 'standCam') return;
    const dx = e.clientX - this.lastPointerX;
    const dy = e.clientY - this.lastPointerY;
    this.lastPointerX = e.clientX;
    this.lastPointerY = e.clientY;
    this.standYawOffset = Math.max(-1.6, Math.min(1.6, this.standYawOffset - dx * 0.0055));
    this.standPitchOffset = Math.max(-0.35, Math.min(0.75, this.standPitchOffset + dy * 0.0045));
  };

  private readonly onPointerUp = (): void => {
    this.draggingStandCam = false;
  };

  public getMode(): CameraMode {
    return this.mode;
  }

  public getStandTarget(): CharacterId | null {
    return this.standTarget;
  }

  public isFreeCamera(): boolean {
    return this.mode === 'free';
  }

  public setFreeCamera(enabled: boolean): void {
    if (enabled) {
      this.mode = 'free';
      this.standTarget = null;
      this.controls.enabled = true;
      this.controls.target.copy(this.lookTarget);
      this.controls.update();
    } else {
      this.mode = 'cinematic';
      this.standTarget = null;
      this.controls.enabled = false;
    }
  }

  public setStandCam(characterId: CharacterId | null): void {
    if (!characterId) {
      this.mode = 'cinematic';
      this.standTarget = null;
      this.controls.enabled = false;
      return;
    }
    if (this.standTarget !== characterId) {
      this.standYawOffset = 0;
      this.standPitchOffset = 0.14;
    }
    this.standTarget = characterId;
    this.mode = 'standCam';
    this.controls.enabled = false;
  }

  public update(
    t: number,
    extraShake = 0,
    rigs?: Record<CharacterId, CharacterRig>,
    dt = 0.016,
    snap = false,
  ): CameraEvalResult {
    if (this.mode === 'free') {
      this.controls.update();
      return {
        dofFocus: this.camera.position.distanceTo(this.controls.target),
        dofBokeh: 0,
      };
    }

    if (this.mode === 'standCam' && this.standTarget && rigs) {
      const rig = rigs[this.standTarget];
      if (rig && rig.root.visible) {
        const useStand = rig.stand.root.visible;
        const anchorPos = useStand ? rig.stand.root.position : rig.root.position;
        const baseYaw = rig.root.rotation.y + this.standYawOffset;
        const scale = useStand ? rig.spec.standScale : rig.spec.heightScale;

        tempFwd.set(Math.sin(baseYaw), 0, Math.cos(baseYaw));
        tempRight.set(Math.cos(baseYaw), 0, -Math.sin(baseYaw));

        // Heroic over-the-Stand-shoulder chase offset looking straight past its fists!
        const distBack = 4.3 * scale;
        const sideShift = 1.75 * scale;
        const heightOffset = (useStand ? 1.55 : 2.2) * scale + this.standPitchOffset * 2.2;

        desiredPos.set(
          anchorPos.x - tempFwd.x * distBack + tempRight.x * sideShift,
          Math.max(0.75, anchorPos.y + heightOffset),
          anchorPos.z - tempFwd.z * distBack + tempRight.z * sideShift,
        );
        desiredLook.set(
          anchorPos.x + tempFwd.x * 4.8,
          Math.max(0.6, anchorPos.y + (useStand ? 0.25 : 1.35) - this.standPitchOffset * 1.4),
          anchorPos.z + tempFwd.z * 4.8,
        );

        // Micro-shake on heavy impacts
        const shakeMag = extraShake * 0.7;
        if (shakeMag > 0.001) {
          desiredPos.x += Math.sin(t * 71.3) * shakeMag;
          desiredPos.y += Math.cos(t * 63.1) * shakeMag;
        }

        const alpha = snap ? 1.0 : Math.min(1, 1 - Math.exp(-8.5 * Math.max(0.001, dt)));
        this.camera.position.lerp(desiredPos, alpha);
        this.lookTarget.lerp(desiredLook, alpha);
        this.camera.lookAt(this.lookTarget);

        const targetFov = 54;
        if (Math.abs(this.camera.fov - targetFov) > 0.05) {
          this.camera.fov += (targetFov - this.camera.fov) * alpha;
          this.camera.updateProjectionMatrix();
        }

        return {
          dofFocus: this.camera.position.distanceTo(anchorPos),
          dofBokeh: 0.45,
        };
      }
      // If selected character hasn't entered or has exited, gracefully fall back to cinematic shot
    }

    // Cinematic Timeline Shot Mode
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

    const shakeMag = (shot.shake ?? 0) + extraShake;
    const sx = shakeMag > 0.001 ? (Math.sin(t * 71.3) * 0.6 + Math.cos(t * 113.7) * 0.4) * shakeMag : 0;
    const sy = shakeMag > 0.001 ? (Math.cos(t * 63.1) * 0.6 + Math.sin(t * 97.9) * 0.4) * shakeMag : 0;

    this.camera.position.set(px + sx, Math.max(0.42, py + sy), pz);
    this.lookTarget.set(lx, ly, lz);
    this.camera.lookAt(this.lookTarget);

    const fov0 = shot.fovStart ?? 46;
    const fov1 = shot.fovEnd ?? fov0;
    const fov = fov0 + (fov1 - fov0) * u;
    if (Math.abs(this.camera.fov - fov) > 0.01) {
      this.camera.fov = fov;
      this.camera.updateProjectionMatrix();
    }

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
    this.domElement.removeEventListener('pointerdown', this.onPointerDown);
    window.removeEventListener('pointermove', this.onPointerMove);
    window.removeEventListener('pointerup', this.onPointerUp);
    this.controls.dispose();
  }
}
