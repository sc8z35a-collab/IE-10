import * as THREE from 'three';
import { getProceduralPbrPack } from '../voxel/ProceduralTextures';
import type { CharacterRig } from '../voxel/CharacterBuilder';
import type { CharacterId, VfxEvent } from '../story/StoryTypes';

interface RibbonTrack {
  anchor: THREE.Object3D;
  mesh: THREE.Mesh;
  geo: THREE.BufferGeometry;
  positions: Float32Array;
  history: THREE.Vector3[];
  width: number;
  headIdx: number;
  filled: number;
  active: boolean;
}

interface CraterDecalItem {
  mesh: THREE.Mesh;
  appearAt: number;
  maxScale: number;
}

const SEGMENTS = 14;
const tempPos = new THREE.Vector3();
const tempUp = new THREE.Vector3(0, 1, 0);
const tempDir = new THREE.Vector3();
const tempSide = new THREE.Vector3();

/**
 * Manages real-time 3D kinetic smear ribbon trails attached to character & Stand wrists,
 * plus persistent ground impact scorch craters and dust burst rings (Q6:A).
 */
export class TrailSystem {
  private readonly root = new THREE.Group();
  private readonly ribbons = new Map<string, RibbonTrack>();
  private readonly craters: CraterDecalItem[] = [];
  private readonly dustRings: Array<{ mesh: THREE.Mesh; mat: THREE.MeshBasicMaterial; t0: number; x: number; z: number; scale: number }> = [];
  private lastT = -1;

  constructor(
    scene: THREE.Scene,
    rigs: Record<CharacterId, CharacterRig>,
    events: readonly VfxEvent[],
  ) {
    this.root.name = 'trail_and_decal_system';
    scene.add(this.root);

    // 1. Create glowing 3D kinetic smear ribbons for protagonist fists + all 10 Stands' power fists!
    for (const [id, rig] of Object.entries(rigs) as Array<[CharacterId, CharacterRig]>) {
      const col = rig.spec.palette.standGlow;
      // Character right fist ribbon for Assault, Mention, Nishimen, Giiru, Memen
      if (id === 'assault' || id === 'mention' || id === 'nishimen' || id === 'giiru' || id === 'memen') {
        this.addRibbon(`${id}_charR`, rig.rightHandTip, col, 0.22);
        this.addRibbon(`${id}_charL`, rig.leftHandTip, rig.spec.palette.accent, 0.18);
      }
      // Every Stand gets a blazing right-fist kinetic smear trail!
      this.addRibbon(`${id}_standR`, rig.stand.rightHandTip, col, 0.34 * rig.spec.standScale);
    }

    // 2. Persistent scorch crater decals & landing/impact dust rings from combat slams
    const pbr = getProceduralPbrPack();
    const craterGeo = new THREE.PlaneGeometry(1, 1);
    craterGeo.rotateX(-Math.PI / 2);

    const dustGeo = new THREE.RingGeometry(0.4, 1.0, 24);
    dustGeo.rotateX(-Math.PI / 2);

    for (const ev of events) {
      if (
        ev.type === 'memenCataclysm' ||
        ev.type === 'drillQuake' ||
        ev.type === 'meltEruption' ||
        ev.type === 'shockwave'
      ) {
        const cMat = new THREE.MeshBasicMaterial({
          map: pbr.craterDecal,
          transparent: true,
          opacity: 0.78,
          depthWrite: false,
        });
        const cMesh = new THREE.Mesh(craterGeo, cMat);
        cMesh.position.set(ev.origin[0], 0.03, ev.origin[2]);
        cMesh.rotation.y = (ev.t * 1.7) % (Math.PI * 2);
        cMesh.visible = false;
        this.root.add(cMesh);
        this.craters.push({
          mesh: cMesh,
          appearAt: ev.t + 0.12,
          maxScale: (ev.type === 'memenCataclysm' ? 8.5 : 4.8) * (ev.scale ?? 1.0),
        });

        const dMat = new THREE.MeshBasicMaterial({
          color: 0xc2b8a8,
          transparent: true,
          opacity: 0,
          side: THREE.DoubleSide,
          depthWrite: false,
        });
        const dMesh = new THREE.Mesh(dustGeo, dMat);
        dMesh.position.set(ev.origin[0], 0.07, ev.origin[2]);
        dMesh.visible = false;
        this.root.add(dMesh);
        this.dustRings.push({
          mesh: dMesh,
          mat: dMat,
          t0: ev.t,
          x: ev.origin[0],
          z: ev.origin[2],
          scale: (ev.scale ?? 1.0) * 3.8,
        });
      }
    }
  }

  private addRibbon(key: string, anchor: THREE.Object3D, colorHex: number, width: number): void {
    const vertCount = SEGMENTS * 2;
    const positions = new Float32Array(vertCount * 3);
    const colors = new Float32Array(vertCount * 3);
    const indices: number[] = [];

    const col = new THREE.Color(colorHex).multiplyScalar(1.65);
    for (let i = 0; i < SEGMENTS; i++) {
      const fade = 1 - i / (SEGMENTS - 1);
      for (let s = 0; s < 2; s++) {
        const idx = (i * 2 + s) * 3;
        colors[idx] = col.r * fade;
        colors[idx + 1] = col.g * fade;
        colors[idx + 2] = col.b * fade;
      }
      if (i < SEGMENTS - 1) {
        const a = i * 2;
        const b = a + 1;
        const c = a + 2;
        const d = a + 3;
        indices.push(a, b, c, b, d, c);
      }
    }

    const geo = new THREE.BufferGeometry();
    geo.setAttribute('position', new THREE.BufferAttribute(positions, 3));
    geo.setAttribute('color', new THREE.BufferAttribute(colors, 3));
    geo.setIndex(indices);

    const mat = new THREE.MeshBasicMaterial({
      vertexColors: true,
      transparent: true,
      opacity: 0.65,
      side: THREE.DoubleSide,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
      toneMapped: false,
    });

    const mesh = new THREE.Mesh(geo, mat);
    mesh.frustumCulled = false;
    mesh.visible = false;
    this.root.add(mesh);

    const history: THREE.Vector3[] = [];
    for (let i = 0; i < SEGMENTS; i++) {
      history.push(new THREE.Vector3());
    }

    this.ribbons.set(key, {
      anchor,
      mesh,
      geo,
      positions,
      history,
      width,
      headIdx: 0,
      filled: 0,
      active: false,
    });
  }

  public clearTrails(): void {
    for (const r of this.ribbons.values()) {
      r.filled = 0;
      r.mesh.visible = false;
    }
  }

  public update(
    t: number,
    rigs: Record<CharacterId, CharacterRig>,
    activeMotionMap: Record<CharacterId, { charTrail: boolean; standTrail: boolean }>,
  ): void {
    // Clear ribbon streaks cleanly on timeline jumps/scrubbing
    if (this.lastT >= 0 && Math.abs(t - this.lastT) > 0.6) {
      this.clearTrails();
    }
    this.lastT = t;

    // 1. Update 3D kinetic smear ribbons
    for (const [id, rig] of Object.entries(rigs) as Array<[CharacterId, CharacterRig]>) {
      const flags = activeMotionMap[id];
      const charR = this.ribbons.get(`${id}_charR`);
      const charL = this.ribbons.get(`${id}_charL`);
      const standR = this.ribbons.get(`${id}_standR`);

      if (charR) this.stepRibbon(charR, rig.root.visible && flags.charTrail);
      if (charL) this.stepRibbon(charL, rig.root.visible && flags.charTrail);
      if (standR) this.stepRibbon(standR, rig.stand.root.visible && flags.standTrail);
    }

    // 2. Update persistent ground impact scorch craters
    for (let i = 0; i < this.craters.length; i++) {
      const c = this.craters[i]!;
      if (t >= c.appearAt) {
        c.mesh.visible = true;
        const grow = Math.min(1, (t - c.appearAt) / 0.35);
        // Fade gently during final dawn restoration
        const dawnFade = t > 342 ? Math.max(0.28, 1 - (t - 342) / 18 * 0.7) : 1;
        c.mesh.scale.setScalar(c.maxScale * (0.35 + 0.65 * grow));
        (c.mesh.material as THREE.MeshBasicMaterial).opacity = 0.72 * dawnFade;
      } else {
        c.mesh.visible = false;
      }
    }

    // 3. Update expanding impact dust rings
    for (let i = 0; i < this.dustRings.length; i++) {
      const d = this.dustRings[i]!;
      const age = t - d.t0;
      if (age >= 0 && age <= 1.35) {
        const p = age / 1.35;
        const ease = 1 - Math.pow(1 - p, 3);
        d.mesh.visible = true;
        d.mesh.scale.setScalar(0.5 + ease * d.scale);
        d.mat.opacity = (1 - p) * 0.42;
      } else {
        d.mesh.visible = false;
      }
    }
  }

  private stepRibbon(r: RibbonTrack, emit: boolean): void {
    if (!emit) {
      if (r.filled > 0) {
        r.filled = Math.max(0, r.filled - 2);
      }
      r.mesh.visible = r.filled >= 2;
      return;
    }

    r.anchor.getWorldPosition(tempPos);

    // Shift history down
    for (let i = SEGMENTS - 1; i > 0; i--) {
      r.history[i]!.copy(r.history[i - 1]!);
    }
    r.history[0]!.copy(tempPos);
    r.filled = Math.min(SEGMENTS, r.filled + 1);

    if (r.filled < 2) {
      r.mesh.visible = false;
      return;
    }

    // Build ribbon strip vertices perpendicular to motion tangent
    for (let i = 0; i < SEGMENTS; i++) {
      const idx = Math.min(i, r.filled - 1);
      const curr = r.history[idx]!;
      const next = r.history[Math.min(idx + 1, r.filled - 1)]!;
      tempDir.subVectors(curr, next);
      if (tempDir.lengthSq() < 0.00001) {
        tempSide.set(0, 1, 0);
      } else {
        tempSide.crossVectors(tempDir, tempUp);
        if (tempSide.lengthSq() < 0.0001) {
          tempSide.set(1, 0, 0);
        } else {
          tempSide.normalize();
        }
      }

      const taper = (1 - i / (SEGMENTS - 1)) * r.width * 0.5;
      const base = i * 6;
      r.positions[base] = curr.x + tempSide.x * taper;
      r.positions[base + 1] = curr.y + tempSide.y * taper;
      r.positions[base + 2] = curr.z + tempSide.z * taper;

      r.positions[base + 3] = curr.x - tempSide.x * taper;
      r.positions[base + 4] = curr.y - tempSide.y * taper;
      r.positions[base + 5] = curr.z - tempSide.z * taper;
    }

    const posAttr = r.geo.getAttribute('position') as THREE.BufferAttribute;
    posAttr.needsUpdate = true;
    r.mesh.visible = true;
  }
}
