import * as THREE from 'three';
import type { CharacterRig } from '../voxel/CharacterBuilder';
import type { CharacterKeyframe } from '../story/StoryTypes';

export interface EvaluatedCharacterState {
  x: number;
  y: number;
  z: number;
  rotY: number;
  visible: boolean;
  action: CharacterKeyframe['action'];
  standAction: CharacterKeyframe['standAction'];
  standDeploy: number;
  auraIntensity: number;
  awakened: number;
  afterimage: number;
  segProgress: number;
}

function lerp(a: number, b: number, t: number): number {
  return a + (b - a) * t;
}

function lerpAngle(a: number, b: number, t: number): number {
  let diff = ((b - a + Math.PI) % (Math.PI * 2)) - Math.PI;
  if (diff < -Math.PI) diff += Math.PI * 2;
  return a + diff * t;
}

function smoothstep(t: number): number {
  const c = Math.min(1, Math.max(0, t));
  return c * c * (3 - 2 * c);
}

/**
 * Deterministically evaluates a character's keyframe track at timestamp `t`.
 */
export function evaluateCharacterTrack(
  track: readonly CharacterKeyframe[],
  t: number,
): EvaluatedCharacterState {
  if (track.length === 0) {
    return {
      x: 0,
      y: 0,
      z: 0,
      rotY: 0,
      visible: false,
      action: 'idle',
      standAction: 'hidden',
      standDeploy: 0,
      auraIntensity: 0,
      awakened: 0,
      afterimage: 0,
      segProgress: 0,
    };
  }

  const first = track[0]!;
  if (t <= first.t) {
    return {
      x: first.x,
      y: first.y,
      z: first.z,
      rotY: first.rotY,
      visible: first.visible,
      action: first.action,
      standAction: first.standAction,
      standDeploy: first.standDeploy,
      auraIntensity: first.auraIntensity,
      awakened: first.awakened ?? 0,
      afterimage: first.afterimage ?? 0,
      segProgress: 0,
    };
  }

  const last = track[track.length - 1]!;
  if (t >= last.t) {
    return {
      x: last.x,
      y: last.y,
      z: last.z,
      rotY: last.rotY,
      visible: last.visible,
      action: last.action,
      standAction: last.standAction,
      standDeploy: last.standDeploy,
      auraIntensity: last.auraIntensity,
      awakened: last.awakened ?? 0,
      afterimage: last.afterimage ?? 0,
      segProgress: 1,
    };
  }

  // Binary search active segment
  let lo = 0;
  let hi = track.length - 1;
  while (lo + 1 < hi) {
    const mid = (lo + hi) >> 1;
    if (track[mid]!.t <= t) lo = mid;
    else hi = mid;
  }

  const k0 = track[lo]!;
  const k1 = track[hi]!;
  const span = Math.max(0.0001, k1.t - k0.t);
  const rawU = (t - k0.t) / span;
  const u = smoothstep(rawU);

  // Instant snap if character wasn't visible at k0 and pops in at k1
  if (!k0.visible && k1.visible) {
    return {
      x: k1.x,
      y: k1.y,
      z: k1.z,
      rotY: k1.rotY,
      visible: rawU > 0.92,
      action: k1.action,
      standAction: k1.standAction,
      standDeploy: k1.standDeploy * rawU,
      auraIntensity: k1.auraIntensity * rawU,
      awakened: k1.awakened ?? 0,
      afterimage: k1.afterimage ?? 0,
      segProgress: rawU,
    };
  }

  let y = lerp(k0.y, k1.y, u);
  // Ballistic acrobatic leap / backflip / wallKick vertical arc!
  if (k0.action === 'leap' || k0.action === 'backflip' || k0.action === 'wallKick') {
    const arcHeight = k0.action === 'wallKick' ? 4.4 : k0.action === 'leap' ? 3.2 : 2.6;
    y += Math.sin(rawU * Math.PI) * arcHeight;
  }

  return {
    x: lerp(k0.x, k1.x, u),
    y,
    z: lerp(k0.z, k1.z, u),
    rotY: lerpAngle(k0.rotY, k1.rotY, u),
    visible: k0.visible,
    action: k0.action,
    standAction: k0.standAction,
    standDeploy: lerp(k0.standDeploy, k1.standDeploy, u),
    auraIntensity: lerp(k0.auraIntensity, k1.auraIntensity, u),
    awakened: lerp(k0.awakened ?? 0, k1.awakened ?? 0, u),
    afterimage: lerp(k0.afterimage ?? 0, k1.afterimage ?? 0, u),
    segProgress: rawU,
  };
}

const tempForward = new THREE.Vector3();
const tempRight = new THREE.Vector3();

/**
 * Applies articulated hierarchical pose solving, IK-grounded stride & jump cycles,
 * JoJo signature poses, Stand summon/barrage afterimage fans, and spring-damper
 * secondary cloth/hair physics to a CharacterRig.
 */
export function updateCharacterRig(
  rig: CharacterRig,
  state: EvaluatedCharacterState,
  t: number,
  dt: number,
  worldScene: THREE.Scene,
): void {
  rig.root.visible = state.visible;
  if (!state.visible) {
    rig.stand.root.visible = false;
    for (const ghost of rig.afterimages) ghost.visible = false;
    return;
  }

  // Ensure Stand & afterimages live in world scene for smooth detached motion trails
  if (rig.stand.root.parent !== worldScene) {
    worldScene.add(rig.stand.root);
  }
  for (const ghost of rig.afterimages) {
    if (ghost.parent !== worldScene) worldScene.add(ghost);
  }

  // Root transform & velocity estimation for spring-damper physics
  const clampedDt = Math.min(0.05, Math.max(0.001, dt));
  const nx = state.x;
  const ny = state.y;
  const nz = state.z;
  rig.velocity.set(
    (nx - rig.prevWorldPos.x) / clampedDt,
    (ny - rig.prevWorldPos.y) / clampedDt,
    (nz - rig.prevWorldPos.z) / clampedDt,
  );
  if (rig.velocity.lengthSq() > 2500) {
    // Timeline jump / scrub reset
    rig.velocity.set(0, 0, 0);
  }
  rig.prevWorldPos.set(nx, ny, nz);

  rig.root.position.set(nx, ny, nz);
  rig.root.rotation.set(0, state.rotY, 0);

  const s = rig.spec.heightScale;
  const basePelvisY = 17 * 0.052 * s;

  // Reset joint transforms cleanly
  rig.pelvis.position.set(0, basePelvisY, 0);
  rig.pelvis.rotation.set(0, 0, 0);
  rig.pelvis.scale.set(1, 1, 1);
  rig.torso.rotation.set(0, 0, 0);
  rig.head.rotation.set(0, 0, 0);

  // Acrobatic takeoff / landing squash-and-stretch kinematics (Q6:A)
  if (state.action === 'leap' || state.action === 'backflip' || state.action === 'wallKick') {
    const u = state.segProgress;
    if (u < 0.14 || u > 0.86) {
      // Crisp squash on launch/impact landing
      const k = u < 0.14 ? 1 - u / 0.14 : (u - 0.86) / 0.14;
      rig.pelvis.scale.set(1 + 0.14 * k, 1 - 0.16 * k, 1 + 0.14 * k);
    } else if (u > 0.3 && u < 0.7) {
      // Mid-air ballistic stretch
      rig.pelvis.scale.set(0.94, 1.09, 0.94);
    }
  }

  // Dynamic facial expressions (articulated voxel eyebrows)
  if (rig.leftBrow.visible && rig.rightBrow.visible) {
    let browAngle = 0.08; // calm determined default
    let browLift = 0;
    if (
      state.action === 'barrageSync' ||
      state.action === 'ultimateBurst' ||
      state.action === 'martialCombo' ||
      state.action === 'standCommand'
    ) {
      browAngle = 0.38; // fierce furrowed battle intensity!
      browLift = -0.025;
    } else if (state.action === 'stagger' || state.action === 'kneel') {
      browAngle = -0.26; // shocked / strained arch
      browLift = 0.03;
    } else if (state.action === 'jojoPose' || state.action === 'victorySalute') {
      browAngle = 0.18; // confident heroic gaze
      browLift = 0.01;
    }
    rig.leftBrow.rotation.z = -browAngle;
    rig.rightBrow.rotation.z = browAngle;
    const baseBrowY = 6.4 * 0.052 * s;
    rig.leftBrow.position.y = baseBrowY + browLift;
    rig.rightBrow.position.y = baseBrowY + browLift;
  }
  rig.leftShoulder.rotation.set(0, 0, 0.08);
  rig.leftForearm.rotation.set(-0.2, 0, 0);
  rig.rightShoulder.rotation.set(0, 0, -0.08);
  rig.rightForearm.rotation.set(-0.2, 0, 0);
  rig.leftHip.rotation.set(0, 0, 0);
  rig.leftShin.rotation.set(0, 0, 0);
  rig.rightHip.rotation.set(0, 0, 0);
  rig.rightShin.rotation.set(0, 0, 0);

  const phase = t * 1.0 + rig.spec.id.length * 0.7;

  // Pose Solver
  switch (state.action) {
    case 'idle': {
      const breathe = Math.sin(phase * 2.8);
      rig.pelvis.position.y = basePelvisY + breathe * 0.025;
      rig.torso.rotation.x = 0.04 + breathe * 0.02;
      rig.leftShoulder.rotation.set(0.08, 0, 0.14);
      rig.rightShoulder.rotation.set(0.08, 0, -0.14);
      rig.leftForearm.rotation.x = -0.35;
      rig.rightForearm.rotation.x = -0.35;
      rig.head.rotation.y = Math.sin(phase * 1.1) * 0.12;
      break;
    }

    case 'walk': {
      const w = t * 6.5;
      const swing = Math.sin(w) * 0.58;
      rig.pelvis.position.y = basePelvisY + Math.abs(Math.cos(w)) * 0.06;
      rig.torso.rotation.y = -swing * 0.25;
      rig.torso.rotation.x = 0.08;
      rig.leftHip.rotation.x = swing;
      rig.leftShin.rotation.x = Math.max(0, -swing * 0.9);
      rig.rightHip.rotation.x = -swing;
      rig.rightShin.rotation.x = Math.max(0, swing * 0.9);
      rig.leftShoulder.rotation.x = -swing * 0.75;
      rig.leftForearm.rotation.x = -0.45;
      rig.rightShoulder.rotation.x = swing * 0.75;
      rig.rightForearm.rotation.x = -0.45;
      break;
    }

    case 'sprint': {
      const w = t * 14.5;
      const swing = Math.sin(w) * 1.1;
      rig.pelvis.position.y = basePelvisY - 0.08 + Math.abs(Math.cos(w)) * 0.14;
      rig.pelvis.rotation.x = 0.28;
      rig.torso.rotation.x = 0.22;
      rig.torso.rotation.y = -swing * 0.35;
      rig.head.rotation.x = -0.28;
      rig.leftHip.rotation.x = swing;
      rig.leftShin.rotation.x = Math.max(0.1, -Math.cos(w) * 1.2);
      rig.rightHip.rotation.x = -swing;
      rig.rightShin.rotation.x = Math.max(0.1, Math.cos(w) * 1.2);
      rig.leftShoulder.rotation.x = -swing * 1.05;
      rig.leftForearm.rotation.x = -1.25;
      rig.rightShoulder.rotation.x = swing * 1.05;
      rig.rightForearm.rotation.x = -1.25;
      break;
    }

    case 'leap': {
      rig.pelvis.rotation.x = 0.34;
      rig.torso.rotation.x = 0.18;
      rig.leftHip.rotation.x = -1.1;
      rig.leftShin.rotation.x = 1.35;
      rig.rightHip.rotation.x = 0.55;
      rig.rightShin.rotation.x = 0.7;
      rig.leftShoulder.rotation.set(-1.35, 0, 0.45);
      rig.rightShoulder.rotation.set(0.85, 0, -0.4);
      rig.leftForearm.rotation.x = -0.7;
      rig.rightForearm.rotation.x = -0.9;
      break;
    }

    case 'backflip': {
      // Full crisp 360-degree tucked aerial backflip!
      rig.pelvis.rotation.x = -state.segProgress * Math.PI * 2;
      rig.leftHip.rotation.x = -1.45;
      rig.leftShin.rotation.x = 1.85;
      rig.rightHip.rotation.x = -1.45;
      rig.rightShin.rotation.x = 1.85;
      rig.leftShoulder.rotation.set(-1.8, 0, 0.35);
      rig.rightShoulder.rotation.set(-1.8, 0, -0.35);
      break;
    }

    case 'wallKick': {
      // Superhuman corkscrew dive-kick off airborne rubble!
      rig.pelvis.rotation.z = Math.sin(state.segProgress * Math.PI) * 0.55;
      rig.pelvis.rotation.x = 0.45;
      rig.torso.rotation.y = 0.5;
      rig.rightHip.rotation.x = -1.42;
      rig.rightShin.rotation.x = 0.15;
      rig.leftHip.rotation.x = 0.4;
      rig.leftShin.rotation.x = 1.3;
      rig.leftShoulder.rotation.set(0.7, 0, 0.9);
      rig.rightShoulder.rotation.set(-1.1, 0, -0.5);
      break;
    }

    case 'martialCombo': {
      // Rapid alternating superhuman punch + roundhouse kick sequence
      const c = t * 15.0;
      const punch = Math.sin(c);
      const kickPhase = Math.sin(c * 0.5);
      rig.pelvis.position.y = basePelvisY - 0.08;
      rig.torso.rotation.y = punch * 0.65;
      rig.torso.rotation.x = 0.16;
      rig.leftShoulder.rotation.set(-1.5 + punch * 0.85, 0, 0.25);
      rig.leftForearm.rotation.x = -0.35 - Math.max(0, -punch) * 1.1;
      rig.rightShoulder.rotation.set(-1.5 - punch * 0.85, 0, -0.25);
      rig.rightForearm.rotation.x = -0.35 - Math.max(0, punch) * 1.1;
      if (kickPhase > 0.45) {
        rig.rightHip.rotation.x = -1.35;
        rig.rightShin.rotation.x = 0.2;
        rig.pelvis.rotation.z = 0.28;
      } else {
        rig.leftHip.rotation.x = -0.35;
        rig.leftShin.rotation.x = 0.45;
        rig.rightHip.rotation.x = 0.35;
        rig.rightShin.rotation.x = 0.25;
      }
      break;
    }

    case 'guard': {
      rig.pelvis.position.y = basePelvisY - 0.14;
      rig.torso.rotation.x = 0.22;
      rig.torso.rotation.y = -0.32;
      rig.leftShoulder.rotation.set(-1.35, 0.55, 0.35);
      rig.leftForearm.rotation.x = -1.45;
      rig.rightShoulder.rotation.set(-1.25, -0.55, -0.35);
      rig.rightForearm.rotation.x = -1.45;
      rig.leftHip.rotation.x = -0.5;
      rig.leftShin.rotation.x = 0.7;
      rig.rightHip.rotation.x = 0.4;
      rig.rightShin.rotation.x = 0.35;
      break;
    }

    case 'stagger': {
      const vib = Math.sin(t * 42) * 0.08;
      rig.pelvis.position.y = basePelvisY - 0.12;
      rig.pelvis.rotation.x = -0.32 + vib;
      rig.torso.rotation.x = -0.25;
      rig.head.rotation.x = -0.35;
      rig.leftShoulder.rotation.set(-0.4, 0, 0.75);
      rig.rightShoulder.rotation.set(-0.3, 0, -0.8);
      rig.leftHip.rotation.x = 0.35;
      rig.rightHip.rotation.x = -0.25;
      break;
    }

    case 'kneel': {
      rig.pelvis.position.y = basePelvisY - 0.38;
      rig.torso.rotation.x = 0.32;
      rig.head.rotation.x = -0.22;
      rig.leftHip.rotation.x = -1.35;
      rig.leftShin.rotation.x = 1.4;
      rig.rightHip.rotation.x = 0.15;
      rig.rightShin.rotation.x = 1.55;
      rig.leftShoulder.rotation.set(-0.6, 0, 0.25);
      rig.rightShoulder.rotation.set(-0.9, 0, -0.15);
      break;
    }

    case 'jojoPose': {
      // Iconic stylized JoJo dramatic silhouette!
      const sway = Math.sin(phase * 2.2) * 0.04;
      rig.pelvis.position.y = basePelvisY - 0.04;
      rig.pelvis.rotation.set(-0.18, 0.35, -0.14);
      rig.torso.rotation.set(-0.28 + sway, -0.45, 0.22);
      rig.head.rotation.set(0.18, 0.28, -0.18);
      // Right arm dramatically pointing forward/skyward; left arm framing face!
      rig.rightShoulder.rotation.set(-2.25, -0.15, -0.38);
      rig.rightForearm.rotation.x = -0.22;
      rig.leftShoulder.rotation.set(-1.75, 0.65, 0.45);
      rig.leftForearm.rotation.set(-1.55, 0, -0.45);
      // Wide theatrical stance
      rig.leftHip.rotation.set(-0.28, 0, 0.22);
      rig.leftShin.rotation.x = 0.35;
      rig.rightHip.rotation.set(0.28, 0, -0.22);
      rig.rightShin.rotation.x = 0.15;
      break;
    }

    case 'standCommand': {
      rig.pelvis.position.y = basePelvisY - 0.06;
      rig.torso.rotation.set(0.14, -0.42, 0);
      rig.head.rotation.y = 0.38;
      rig.rightShoulder.rotation.set(-1.55, 0.12, -0.08);
      rig.rightForearm.rotation.x = -0.05; // crisp point forward!
      rig.leftShoulder.rotation.set(0.35, 0, 0.42);
      rig.leftForearm.rotation.x = -0.8;
      rig.leftHip.rotation.x = -0.35;
      rig.leftShin.rotation.x = 0.42;
      rig.rightHip.rotation.x = 0.35;
      rig.rightShin.rotation.x = 0.22;
      break;
    }

    case 'barrageSync': {
      const pulse = Math.sin(t * 24) * 0.07;
      rig.pelvis.position.y = basePelvisY - 0.1;
      rig.torso.rotation.set(0.24, pulse, 0);
      rig.rightShoulder.rotation.set(-1.65, 0, -0.2 + pulse);
      rig.leftShoulder.rotation.set(-1.45, 0, 0.3 - pulse);
      rig.leftForearm.rotation.x = -0.8;
      rig.rightForearm.rotation.x = -0.5;
      rig.leftHip.rotation.x = -0.42;
      rig.leftShin.rotation.x = 0.55;
      rig.rightHip.rotation.x = 0.42;
      rig.rightShin.rotation.x = 0.25;
      break;
    }

    case 'ultimateBurst': {
      rig.pelvis.position.y = basePelvisY + 0.08 + Math.sin(t * 16) * 0.04;
      rig.torso.rotation.x = -0.24;
      rig.head.rotation.x = -0.32;
      rig.leftShoulder.rotation.set(-2.55, 0, 0.55);
      rig.rightShoulder.rotation.set(-2.55, 0, -0.55);
      rig.leftForearm.rotation.x = -0.3;
      rig.rightForearm.rotation.x = -0.3;
      rig.leftHip.rotation.set(0.18, 0, 0.2);
      rig.rightHip.rotation.set(0.18, 0, -0.2);
      break;
    }

    case 'floatMenacing': {
      // Memen's iconic ominous levitation!
      rig.pelvis.position.y = basePelvisY + 0.25 + Math.sin(t * 2.6) * 0.16;
      rig.torso.rotation.x = -0.1;
      rig.leftShoulder.rotation.set(-0.35, 0, 0.62);
      rig.rightShoulder.rotation.set(-0.35, 0, -0.62);
      rig.leftForearm.rotation.x = -0.35;
      rig.rightForearm.rotation.x = -0.35;
      rig.leftHip.rotation.x = 0.22;
      rig.leftShin.rotation.x = 0.35;
      rig.rightHip.rotation.x = 0.08;
      rig.rightShin.rotation.x = 0.2;
      break;
    }

    case 'defeated': {
      rig.pelvis.position.y = 0.22;
      rig.pelvis.rotation.x = -Math.PI * 0.46;
      rig.leftShoulder.rotation.set(-0.4, 0, 0.9);
      rig.rightShoulder.rotation.set(-0.3, 0, -0.8);
      rig.leftHip.rotation.x = 0.2;
      rig.rightHip.rotation.x = -0.15;
      break;
    }

    case 'victorySalute': {
      rig.pelvis.position.y = basePelvisY + Math.sin(t * 2.2) * 0.02;
      rig.torso.rotation.set(-0.08, -0.18, 0);
      rig.rightShoulder.rotation.set(-2.75, 0, -0.18);
      rig.rightForearm.rotation.x = -0.15;
      rig.leftShoulder.rotation.set(0.15, 0, 0.28);
      rig.leftForearm.rotation.x = -0.65;
      break;
    }
  }

  // Spring-damper physics for capes, scarves, and twin-tails
  const speed = Math.min(20, rig.velocity.length());
  const auraUpdraft = state.auraIntensity * 0.35;
  for (let i = 0; i < rig.springSegments.length; i++) {
    const seg = rig.springSegments[i]!;
    const targetX =
      seg.baseRotX +
      speed * 0.055 +
      auraUpdraft +
      Math.sin(t * 5.2 - i * 0.9) * (0.09 + speed * 0.015 + auraUpdraft * 0.4);
    const targetZ = seg.baseRotZ + Math.cos(t * 4.1 - i * 1.1) * (0.06 + auraUpdraft * 0.25);

    const stiffness = 62;
    const damping = 9.5;
    seg.velX += (targetX - seg.rotX) * stiffness * clampedDt;
    seg.velZ += (targetZ - seg.rotZ) * stiffness * clampedDt;
    seg.velX *= Math.max(0, 1 - damping * clampedDt);
    seg.velZ *= Math.max(0, 1 - damping * clampedDt);
    seg.rotX = Math.min(1.55, Math.max(-0.4, seg.rotX + seg.velX * clampedDt));
    seg.rotZ = Math.min(0.85, Math.max(-0.85, seg.rotZ + seg.velZ * clampedDt));
    seg.pivot.rotation.set(seg.rotX, 0, seg.rotZ);
  }

  // Character ground aura ring
  const auraMat = rig.auraBase.material as THREE.MeshBasicMaterial;
  if (state.auraIntensity > 0.05) {
    rig.auraBase.visible = true;
    const pulse = 1 + Math.sin(t * 14) * 0.12;
    rig.auraBase.scale.setScalar((0.75 + state.auraIntensity * 0.5) * pulse);
    rig.auraBase.rotation.z = t * 2.5;
    auraMat.opacity = Math.min(0.88, state.auraIntensity * 0.55);
  } else {
    rig.auraBase.visible = false;
  }

  // Superhuman speed afterimage shells
  for (let i = 0; i < rig.afterimages.length; i++) {
    const ghost = rig.afterimages[i]!;
    const gMat = ghost.material as THREE.MeshBasicMaterial;
    if (state.afterimage > 0.08 && speed > 1.2) {
      ghost.visible = true;
      const lag = (i + 1) * 0.045;
      ghost.position.set(
        nx - rig.velocity.x * lag,
        ny + 0.95 * s - rig.velocity.y * lag * 0.5,
        nz - rig.velocity.z * lag,
      );
      ghost.rotation.set(0, state.rotY, 0);
      gMat.opacity = state.afterimage * (0.42 - i * 0.11);
    } else {
      ghost.visible = false;
    }
  }

  // Update Articulated Stand Rig
  updateStandRig(rig, state, t);
}

function updateStandRig(rig: CharacterRig, state: EvaluatedCharacterState, t: number): void {
  const stand = rig.stand;
  const deploy = state.standDeploy;
  if (deploy <= 0.02 || state.standAction === 'hidden') {
    stand.root.visible = false;
    return;
  }
  stand.root.visible = true;

  // Compute Stand world offset relative to user's facing direction
  tempForward.set(Math.sin(state.rotY), 0, Math.cos(state.rotY));
  tempRight.set(Math.cos(state.rotY), 0, -Math.sin(state.rotY));

  const isAttacking =
    state.standAction === 'barrage' ||
    state.standAction === 'heavyStrike' ||
    state.standAction === 'beamCast' ||
    state.standAction === 'drillSurge' ||
    state.standAction === 'cataclysm' ||
    state.standAction === 'awakenedStrike';

  const forwardDist = isAttacking ? 1.85 : -0.95;
  const sideDist = isAttacking ? 0.0 : 0.72;
  const hoverBase =
    rig.spec.standArchetype === 'apocalypseFourArm' ? 2.55 : isAttacking ? 1.45 : 1.78;
  const hoverBob = Math.sin(t * 3.8 + rig.spec.id.length) * 0.18;

  stand.root.position.set(
    state.x + tempForward.x * forwardDist * deploy + tempRight.x * sideDist * deploy,
    state.y + hoverBase * deploy + hoverBob,
    state.z + tempForward.z * forwardDist * deploy + tempRight.z * sideDist * deploy,
  );
  stand.root.rotation.set(0, state.rotY, 0);

  // Materialize scale bounce
  const popScale = 0.25 + 0.75 * deploy;
  stand.bodyPivot.scale.setScalar(
    state.standAction === 'shatter'
      ? Math.max(0.05, popScale * (1 - state.segProgress * 0.85))
      : popScale,
  );

  // Dynamic HDR glow surge calibrated for filmic selective Bloom without washout
  const glowBoost = 0.65 + state.auraIntensity * 0.22 + state.awakened * 0.38;
  for (const em of stand.emissiveMaterials) {
    if (state.awakened > 0.25) {
      em.color.setRGB(
        0.95 + state.awakened * 0.45,
        0.9 + state.awakened * 0.38,
        0.85 + state.awakened * 0.35,
      );
    } else {
      em.color.setScalar(glowBoost);
    }
  }

  // Halo & Drill continuous animations
  if (stand.halo) {
    stand.halo.rotation.z = t * (state.standAction === 'cataclysm' ? 3.8 : 1.2);
  }
  if (stand.drillLeft) {
    stand.drillLeft.rotation.y = t * (state.standAction === 'drillSurge' ? 28.0 : 9.0);
  }
  if (stand.drillRight) {
    stand.drillRight.rotation.y = -t * (state.standAction === 'drillSurge' ? 28.0 : 9.0);
  }

  // Stand Pose Solver
  stand.torso.rotation.set(0, 0, 0);
  stand.head.rotation.set(0, 0, 0);
  stand.leftShoulder.rotation.set(-0.35, 0, 0.35);
  stand.leftForearm.rotation.set(-0.6, 0, 0);
  stand.rightShoulder.rotation.set(-0.35, 0, -0.35);
  stand.rightForearm.rotation.set(-0.6, 0, 0);
  stand.barrageGroup.visible = false;

  if (stand.extraLeftShoulder && stand.extraRightShoulder) {
    stand.extraLeftShoulder.rotation.set(-0.5, 0, 0.65);
    stand.extraRightShoulder.rotation.set(-0.5, 0, -0.65);
  }

  switch (state.standAction) {
    case 'summon': {
      stand.torso.rotation.x = -0.22;
      stand.leftShoulder.rotation.set(-0.9, 0, 0.85);
      stand.rightShoulder.rotation.set(-0.9, 0, -0.85);
      break;
    }
    case 'hoverGuard': {
      stand.torso.rotation.y = Math.sin(t * 2.1) * 0.14;
      stand.leftShoulder.rotation.set(-0.95, 0.45, 0.4);
      stand.leftForearm.rotation.x = -1.1;
      stand.rightShoulder.rotation.set(-0.95, -0.45, -0.4);
      stand.rightForearm.rotation.x = -1.1;
      break;
    }
    case 'barrage':
    case 'awakenedStrike': {
      // ICONIC STAND RUSH BARRAGE WITH 8 GLOWING AFTERIMAGE FISTS!
      const fast = t * 44.0;
      const alt = Math.sin(fast);
      stand.torso.rotation.set(0.25, alt * 0.35, 0);
      stand.leftShoulder.rotation.set(-1.55 + alt * 0.55, 0, 0.25);
      stand.leftForearm.rotation.x = -0.25 - Math.max(0, -alt) * 0.9;
      stand.rightShoulder.rotation.set(-1.55 - alt * 0.55, 0, -0.25);
      stand.rightForearm.rotation.x = -0.25 - Math.max(0, alt) * 0.9;
      if (stand.extraLeftShoulder && stand.extraRightShoulder) {
        stand.extraLeftShoulder.rotation.set(-1.5 - alt * 0.6, 0, 0.45);
        stand.extraRightShoulder.rotation.set(-1.5 + alt * 0.6, 0, -0.45);
      }

      stand.barrageGroup.visible = true;
      for (let i = 0; i < stand.barrageFists.length; i++) {
        const fist = stand.barrageFists[i]!;
        const cycle = (t * 16 + i * 0.37) % 1.0;
        const spreadX = ((i % 4) - 1.5) * 0.44 + Math.sin(t * 32 + i * 2) * 0.14;
        const spreadY = (Math.floor(i / 4) - 0.5) * 0.55 + Math.cos(t * 29 + i) * 0.14;
        fist.position.set(spreadX, spreadY, cycle * 1.95);
        fist.scale.set(0.85, 0.85, 0.8 + cycle * 0.9);
      }
      break;
    }
    case 'heavyStrike':
    case 'drillSurge': {
      const lunge = Math.sin(t * 12) * 0.25;
      stand.torso.rotation.set(0.35, -0.45, 0);
      stand.rightShoulder.rotation.set(-1.75 + lunge, 0, -0.15);
      stand.rightForearm.rotation.x = -0.1;
      stand.leftShoulder.rotation.set(-1.55 - lunge, 0, 0.2);
      stand.leftForearm.rotation.x = -0.15;
      break;
    }
    case 'beamCast':
    case 'domainPulse':
    case 'timeCone': {
      stand.torso.rotation.x = -0.16;
      stand.leftShoulder.rotation.set(-1.55, 0.2, 0.35);
      stand.rightShoulder.rotation.set(-1.55, -0.2, -0.35);
      stand.leftForearm.rotation.x = -0.15;
      stand.rightForearm.rotation.x = -0.15;
      break;
    }
    case 'cataclysm': {
      // Memen's four-armed sky-rending destruction pose!
      stand.torso.rotation.x = -0.24;
      stand.leftShoulder.rotation.set(-2.45, 0, 0.65);
      stand.rightShoulder.rotation.set(-2.45, 0, -0.65);
      if (stand.extraLeftShoulder && stand.extraRightShoulder) {
        stand.extraLeftShoulder.rotation.set(-1.45, 0, 0.95);
        stand.extraRightShoulder.rotation.set(-1.45, 0, -0.95);
      }
      stand.barrageGroup.visible = true;
      for (let i = 0; i < stand.barrageFists.length; i++) {
        const fist = stand.barrageFists[i]!;
        const a = (i / stand.barrageFists.length) * Math.PI * 2 + t * 5.0;
        fist.position.set(Math.cos(a) * 1.4, Math.sin(a) * 1.1, 0.9 + Math.sin(t * 14 + i) * 0.5);
        fist.scale.setScalar(1.25);
      }
      break;
    }
    case 'shatter': {
      stand.torso.rotation.set(Math.sin(t * 45) * 0.25, t * 4.5, Math.cos(t * 39) * 0.25);
      stand.leftShoulder.rotation.set(-1.9, 0, 1.1);
      stand.rightShoulder.rotation.set(-1.9, 0, -1.1);
      break;
    }
    default:
      break;
  }

  // Stand Aura Ring pulse
  stand.auraRing.rotation.z = -t * 3.2;
  stand.auraRing.scale.setScalar(0.85 + deploy * 0.4 + Math.sin(t * 10) * 0.1);
}
