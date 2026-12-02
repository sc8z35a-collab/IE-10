import * as THREE from 'three';
import { VoxelGrid } from '../voxel/VoxelMesher';
import type { EnvironmentState, VfxEvent } from '../story/StoryTypes';

interface VfxRenderPoolItem {
  event: VfxEvent;
  group: THREE.Group;
  updateFn: (localT: number, progress: number) => void;
}

// 5x7 voxel pixel bitmaps for iconic 3D JoJo-style Japanese katakana SFX
const GLYPH_MAPS: Record<string, string[]> = {
  ゴ: [
    '11111',
    '00001',
    '00001',
    '00001',
    '11111',
    '00000',
    '00000',
  ],
  ド: [
    '01000',
    '01011',
    '01100',
    '01010',
    '01001',
    '01000',
    '01000',
  ],
  オ: [
    '00100',
    '11111',
    '00100',
    '01100',
    '10100',
    '00100',
    '01100',
  ],
  ラ: [
    '01110',
    '00000',
    '11111',
    '00001',
    '00010',
    '00100',
    '01000',
  ],
  ァ: [
    '00000',
    '11111',
    '00010',
    '00100',
    '00100',
    '01000',
    '00000',
  ],
  バ: [
    '00011',
    '01010',
    '01010',
    '10001',
    '10001',
    '00000',
    '00000',
  ],
  ン: [
    '10000',
    '01001',
    '00001',
    '00010',
    '00100',
    '11000',
    '00000',
  ],
  ズ: [
    '11110',
    '00010',
    '00100',
    '01010',
    '10001',
    '00000',
    '00000',
  ],
  ガ: [
    '00101',
    '11111',
    '00101',
    '01001',
    '10010',
    '00000',
    '00000',
  ],
  ー: [
    '00000',
    '00000',
    '11111',
    '00000',
    '00000',
    '00000',
    '00000',
  ],
  '!': [
    '00100',
    '00100',
    '00100',
    '00100',
    '00100',
    '00000',
    '00100',
  ],
};

function buildVoxelOnomatopoeia(text: string, colorHex: number): THREE.Group {
  const g = new VoxelGrid();
  const chars = Array.from(text);
  const stride = 7;
  const totalW = chars.length * stride;
  const startX = -Math.floor(totalW / 2);

  chars.forEach((ch, idx) => {
    const bmp = GLYPH_MAPS[ch] ?? GLYPH_MAPS['ゴ']!;
    const ox = startX + idx * stride;
    const oy = idx * 1; // iconic diagonal menacing JoJo slant!
    for (let row = 0; row < bmp.length; row++) {
      const line = bmp[row]!;
      for (let col = 0; col < line.length; col++) {
        if (line[col] === '1') {
          // Dark ink thick outline + glowing front face
          g.box(ox + col - 1, oy + (6 - row) - 1, -1, ox + col + 1, oy + (6 - row) + 1, -1, 0x09080c, 'matte', 0);
          g.set(ox + col, oy + (6 - row), 0, colorHex, 'emissive', 0);
        }
      }
    }
  });

  const built = g.buildMeshes(0.12, {
    pivot: [0, 3, 0],
    castShadow: false,
    receiveShadow: false,
    emissiveBoost: 1.75,
  });
  return built.group;
}

/**
 * Deterministic timeline-driven GPU-instanced VFX engine + ambient atmospheric
 * voxel particle system + 3D extruded JoJo voxel onomatopoeia glyphs.
 * Because every VFX cue is evaluated deterministically from `t`, both continuous
 * playback and instant timeline scrubbing reproduce identical frame-accurate visuals.
 */
export class VfxSystem {
  private readonly root = new THREE.Group();
  private readonly items: VfxRenderPoolItem[] = [];
  private readonly ambientInstanced: THREE.InstancedMesh;
  private readonly ambientSeeds: Float32Array;
  private readonly ambientCount = 340;
  private readonly dummy = new THREE.Object3D();
  private readonly tempColor = new THREE.Color();

  constructor(scene: THREE.Scene, events: readonly VfxEvent[]) {
    this.root.name = 'vfx_system';
    scene.add(this.root);

    // 1. Ambient atmospheric micro-voxel particles (fireflies / rain / volcanic embers / dawn motes)
    const ambGeo = new THREE.BoxGeometry(0.1, 0.1, 0.1);
    const ambMat = new THREE.MeshBasicMaterial({
      color: 0xffffff,
      toneMapped: false,
      transparent: true,
      opacity: 0.78,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
    });
    this.ambientInstanced = new THREE.InstancedMesh(ambGeo, ambMat, this.ambientCount);
    this.ambientInstanced.frustumCulled = false;
    this.ambientSeeds = new Float32Array(this.ambientCount * 4);
    for (let i = 0; i < this.ambientCount; i++) {
      this.ambientSeeds[i * 4 + 0] = (Math.sin(i * 12.9898) * 43758.5453) % 1;
      this.ambientSeeds[i * 4 + 1] = (Math.sin(i * 78.233) * 24634.6345) % 1;
      this.ambientSeeds[i * 4 + 2] = (Math.sin(i * 39.425) * 19582.1234) % 1;
      this.ambientSeeds[i * 4 + 3] = 0.45 + Math.abs(Math.sin(i * 5.71)) * 1.1;
    }
    this.root.add(this.ambientInstanced);

    // 2. Build deterministic VFX rigs for all timeline combat events
    for (const ev of events) {
      const item = this.buildEventRig(ev);
      item.group.visible = false;
      this.root.add(item.group);
      this.items.push(item);
    }
  }

  private buildEventRig(ev: VfxEvent): VfxRenderPoolItem {
    const group = new THREE.Group();
    const ox = ev.origin[0];
    const oy = ev.origin[1];
    const oz = ev.origin[2];
    const tx = ev.target?.[0] ?? ox;
    const ty = ev.target?.[1] ?? oy;
    const tz = ev.target?.[2] ?? oz + 6;
    const sc = ev.scale ?? 1.0;

    const glowMat = (hex: number, boost = 1.65, opacity = 0.8) =>
      new THREE.MeshBasicMaterial({
        color: new THREE.Color(hex).multiplyScalar(boost),
        transparent: true,
        opacity,
        toneMapped: false,
        blending: THREE.AdditiveBlending,
        depthWrite: false,
        side: THREE.DoubleSide,
      });

    switch (ev.type) {
      case 'onomatopoeia': {
        const glyph = buildVoxelOnomatopoeia(ev.label ?? 'ゴゴゴ', ev.color);
        group.add(glyph);
        group.position.set(ox, Math.max(1.8, oy - 0.55), oz);
        return {
          event: ev,
          group,
          updateFn: (localT, p) => {
            const pop = p < 0.14 ? p / 0.14 : p > 0.85 ? (1 - p) / 0.15 : 1;
            const shake = Math.sin(localT * 46) * 0.06;
            group.position.set(ox + shake, Math.max(1.8, oy - 0.55) + p * 0.65 + Math.cos(localT * 38) * 0.05, oz);
            group.scale.setScalar(sc * (0.58 + 0.36 * pop));
            group.rotation.z = Math.sin(localT * 18) * 0.05;
          },
        };
      }

      case 'shockwave':
      case 'standAuraBurst': {
        // Sleek expanding ground shockwave + rising spiraling energy shards (keeps character 100% crisp!)
        const ringMat = glowMat(ev.color, 1.7, 0.78);
        const ring = new THREE.Mesh(new THREE.TorusGeometry(1.0, 0.09, 8, 32), ringMat);
        ring.rotation.x = Math.PI / 2;
        group.add(ring);

        const ring2Mat = glowMat(ev.secondaryColor ?? ev.color, 1.5, 0.45);
        const ring2 = new THREE.Mesh(new THREE.TorusGeometry(1.1, 0.05, 8, 32), ring2Mat);
        ring2.rotation.x = Math.PI / 2;
        ring2.position.y = 1.6;
        group.add(ring2);

        const shards: THREE.Mesh[] = [];
        const sGeo = new THREE.BoxGeometry(0.18, 0.34, 0.18);
        const sMat = glowMat(ev.color, 1.85, 0.88);
        for (let i = 0; i < 20; i++) {
          const m = new THREE.Mesh(sGeo, sMat);
          group.add(m);
          shards.push(m);
        }
        group.position.set(ox, oy, oz);
        return {
          event: ev,
          group,
          updateFn: (_localT, p) => {
            const ease = 1 - Math.pow(1 - p, 3);
            ring.scale.setScalar((0.5 + ease * 6.5) * sc);
            ringMat.opacity = (1 - p) * 0.78;
            ring2.scale.setScalar((0.7 + ease * 3.2) * sc);
            ring2.position.y = (0.4 + p * 3.8) * sc;
            ring2Mat.opacity = Math.sin(p * Math.PI) * 0.48;
            for (let i = 0; i < shards.length; i++) {
              const a = (i / shards.length) * Math.PI * 2 + p * 4.2;
              const r = (1.1 + ease * 2.8 + (i % 3) * 0.4) * sc;
              const h = ((p * 3.4 + (i % 5) * 0.45) % 4.2) * sc;
              shards[i]!.position.set(Math.cos(a) * r, h, Math.sin(a) * r);
              shards[i]!.rotation.set(p * 5 + i, p * 4, 0);
            }
          },
        };
      }

      case 'crimsonSpikes': {
        const spikes: THREE.Mesh[] = [];
        const spGeo = new THREE.ConeGeometry(0.32, 3.6, 4);
        const spMat = new THREE.MeshStandardMaterial({
          color: ev.color,
          emissive: ev.color,
          emissiveIntensity: 0.75,
          roughness: 0.25,
          metalness: 0.45,
        });
        for (let i = 0; i < 14; i++) {
          const m = new THREE.Mesh(spGeo, spMat);
          group.add(m);
          spikes.push(m);
        }
        return {
          event: ev,
          group,
          updateFn: (_localT, p) => {
            for (let i = 0; i < spikes.length; i++) {
              const frac = i / (spikes.length - 1);
              const px = ox + (tx - ox) * frac + Math.sin(i * 2.7) * 1.4;
              const pz = oz + (tz - oz) * frac + Math.cos(i * 3.1) * 1.4;
              const appear = Math.min(1, Math.max(0, (p - frac * 0.45) / 0.18));
              const retract = p > 0.78 ? (1 - p) / 0.22 : 1;
              const h = appear * retract * sc;
              const sp = spikes[i]!;
              sp.position.set(px, oy + h * 1.4 - 0.3, pz);
              sp.scale.set(0.6 + 0.5 * h, Math.max(0.01, h * (0.8 + (i % 3) * 0.35)), 0.6 + 0.5 * h);
              sp.rotation.set(Math.sin(i) * 0.24, i * 0.7, Math.cos(i) * 0.24);
            }
          },
        };
      }

      case 'prismLasers': {
        const nodes: THREE.Mesh[] = [];
        const beams: THREE.Mesh[] = [];
        const nGeo = new THREE.OctahedronGeometry(0.42, 0);
        const bGeo = new THREE.CylinderGeometry(0.055, 0.055, 1, 6);
        bGeo.rotateX(Math.PI / 2);
        const nMat = glowMat(ev.color, 1.75, 0.85);
        const bMat = glowMat(ev.secondaryColor ?? ev.color, 1.9, 0.8);
        const radius = 5.5 * sc;
        for (let i = 0; i < 6; i++) {
          const ang = (i / 6) * Math.PI * 2;
          const n = new THREE.Mesh(nGeo, nMat);
          n.position.set(tx + Math.cos(ang) * radius, ty + 2.8 + (i % 2) * 1.4, tz + Math.sin(ang) * radius);
          group.add(n);
          nodes.push(n);

          const beam = new THREE.Mesh(bGeo, bMat);
          group.add(beam);
          beams.push(beam);
        }
        const targetVec = new THREE.Vector3(tx, ty + 1.1, tz);
        const midVec = new THREE.Vector3();
        return {
          event: ev,
          group,
          updateFn: (localT, p) => {
            const beamOn = Math.sin(Math.min(1, p / 0.85) * Math.PI);
            for (let i = 0; i < nodes.length; i++) {
              const ang = (i / nodes.length) * Math.PI * 2 + localT * 0.9;
              const n = nodes[i]!;
              n.position.set(tx + Math.cos(ang) * radius, ty + 2.6 + Math.sin(localT * 3 + i) * 0.7, tz + Math.sin(ang) * radius);
              n.rotation.set(localT * 2.2, localT * 3.1, 0);
              const b = beams[i]!;
              midVec.copy(n.position).lerp(targetVec, 0.5);
              b.position.copy(midVec);
              b.lookAt(targetVec);
              const dist = n.position.distanceTo(targetVec);
              b.scale.set(1 + beamOn * 1.2, 1 + beamOn * 1.2, dist * Math.min(1, p * 4));
            }
            bMat.opacity = beamOn * 0.82;
            nMat.opacity = Math.min(1, p * 5) * (p > 0.85 ? (1 - p) / 0.15 : 1);
          },
        };
      }

      case 'phantomSlash':
      case 'westBarrier': {
        const isBarrier = ev.type === 'westBarrier';
        const arcMat = glowMat(ev.color, 1.65, isBarrier ? 0.36 : 0.82);
        const mesh = isBarrier
          ? new THREE.Mesh(new THREE.CylinderGeometry(3.2 * sc, 3.2 * sc, 3.6 * sc, 6, 1, true), arcMat)
          : new THREE.Mesh(new THREE.TorusGeometry(2.4 * sc, 0.14 * sc, 6, 24, Math.PI * 0.85), arcMat);
        group.add(mesh);
        group.position.set(ox, oy + 1.4, oz);
        return {
          event: ev,
          group,
          updateFn: (localT, p) => {
            if (isBarrier) {
              const pulse = Math.sin(p * Math.PI);
              mesh.scale.setScalar(0.5 + 0.7 * Math.min(1, p * 4));
              mesh.rotation.y = localT * 1.8;
              arcMat.opacity = pulse * 0.38;
            } else {
              group.position.set(
                ox + (tx - ox) * p,
                oy + 1.4 + (ty - oy) * p,
                oz + (tz - oz) * p,
              );
              mesh.rotation.set(0.35, Math.atan2(tx - ox, tz - oz), p * 5.2);
              mesh.scale.setScalar(0.7 + p * 1.1);
              arcMat.opacity = (1 - p) * 0.85;
            }
          },
        };
      }

      case 'meltEruption':
      case 'drillQuake': {
        const isDrill = ev.type === 'drillQuake';
        const pillars: THREE.Mesh[] = [];
        const pGeo = new THREE.BoxGeometry(0.95, 4.2, 0.95);
        const pMat = isDrill
          ? new THREE.MeshStandardMaterial({ color: 0x5c554c, roughness: 0.88, metalness: 0.1 })
          : new THREE.MeshStandardMaterial({
              color: ev.color,
              emissive: ev.color,
              emissiveIntensity: 0.9,
              roughness: 0.35,
              metalness: 0.2,
            });
        for (let i = 0; i < 12; i++) {
          const m = new THREE.Mesh(pGeo, pMat);
          group.add(m);
          pillars.push(m);
        }
        return {
          event: ev,
          group,
          updateFn: (_localT, p) => {
            for (let i = 0; i < pillars.length; i++) {
              const ang = (i / pillars.length) * Math.PI * 2;
              const r = (2.2 + (i % 3) * 1.9 + p * 3.8) * sc;
              const rise = Math.sin(Math.min(1, p * 1.15) * Math.PI);
              const m = pillars[i]!;
              m.position.set(ox + Math.cos(ang) * r, oy + rise * (1.8 + (i % 3) * 0.9) - 1.2, oz + Math.sin(ang) * r);
              m.rotation.set(Math.cos(ang) * 0.25, ang, Math.sin(ang) * 0.25);
              m.scale.set(0.75 + (i % 2) * 0.4, Math.max(0.05, rise * 1.25), 0.75 + (i % 2) * 0.4);
            }
          },
        };
      }

      case 'chronoCone': {
        const coneMat = glowMat(ev.color, 1.4, 0.22);
        const cone = new THREE.Mesh(new THREE.ConeGeometry(6.8 * sc, 9.5 * sc, 24, 1, true), coneMat);
        cone.position.y = 4.75 * sc;
        cone.rotation.x = Math.PI;
        group.add(cone);

        const ring1Mat = glowMat(ev.secondaryColor ?? 0xdba94c, 1.75, 0.72);
        const ring1 = new THREE.Mesh(new THREE.TorusGeometry(4.8 * sc, 0.1, 6, 24), ring1Mat);
        ring1.rotation.x = Math.PI / 2;
        ring1.position.y = 2.4;
        group.add(ring1);

        const ring2 = new THREE.Mesh(new THREE.TorusGeometry(2.8 * sc, 0.08, 6, 18), ring1Mat);
        ring2.rotation.x = Math.PI / 2;
        ring2.position.y = 5.4;
        group.add(ring2);

        group.position.set(ox, oy, oz);
        return {
          event: ev,
          group,
          updateFn: (localT, p) => {
            const env = Math.sin(p * Math.PI);
            cone.scale.setScalar(0.35 + env * 0.85);
            cone.rotation.y = localT * 1.2;
            ring1.rotation.z = -localT * 2.4;
            ring2.rotation.z = localT * 3.6;
            coneMat.opacity = env * 0.22;
            ring1Mat.opacity = env * 0.72;
          },
        };
      }

      case 'memenCataclysm':
      case 'terrainShatter': {
        // Dramatic obsidian void singularity + crimson/gold shockwave rings + 32 flying voxel rocks!
        // Never blinds the camera; showcases Memen's 4-armed Apocalypse Memento dramatically!
        const voidCore = new THREE.Mesh(
          new THREE.IcosahedronGeometry(0.95, 1),
          new THREE.MeshBasicMaterial({ color: 0x0b0509 }),
        );
        voidCore.position.y = 4.6;
        group.add(voidCore);

        const cageMat = glowMat(ev.color, 1.85, 0.8);
        const cage = new THREE.Mesh(
          new THREE.IcosahedronGeometry(1.22, 1),
          new THREE.MeshBasicMaterial({
            color: new THREE.Color(ev.color).multiplyScalar(1.9),
            wireframe: true,
            transparent: true,
            opacity: 0.72,
            toneMapped: false,
          }),
        );
        cage.position.y = 4.6;
        group.add(cage);

        const waveMat = glowMat(ev.secondaryColor ?? 0xffaa2b, 1.9, 0.85);
        const wave = new THREE.Mesh(new THREE.TorusGeometry(1.2, 0.16, 8, 36), waveMat);
        wave.rotation.x = Math.PI / 2;
        group.add(wave);

        const wave2 = new THREE.Mesh(new THREE.TorusGeometry(1.2, 0.12, 8, 36), cageMat);
        wave2.rotation.x = Math.PI * 0.35;
        wave2.position.y = 2.6;
        group.add(wave2);

        const debris: Array<{ mesh: THREE.Mesh; vx: number; vy: number; vz: number }> = [];
        const dGeo = new THREE.BoxGeometry(0.54, 0.54, 0.54);
        const dMat = new THREE.MeshStandardMaterial({ color: 0x3b383f, roughness: 0.82, metalness: 0.18 });
        const dGlow = new THREE.MeshStandardMaterial({
          color: 0x261214,
          emissive: ev.color,
          emissiveIntensity: 1.4,
          roughness: 0.4,
        });
        for (let i = 0; i < 32; i++) {
          const a = (i / 32) * Math.PI * 2 + (i % 5) * 0.2;
          const spd = 4.2 + (i % 7) * 1.9;
          const m = new THREE.Mesh(dGeo, i % 4 === 0 ? dGlow : dMat);
          group.add(m);
          debris.push({
            mesh: m,
            vx: Math.cos(a) * spd,
            vy: 6.2 + (i % 5) * 2.2,
            vz: Math.sin(a) * spd,
          });
        }
        group.position.set(ox, oy + 0.6, oz);
        return {
          event: ev,
          group,
          updateFn: (localT, p) => {
            const ease = 1 - Math.pow(1 - p, 3);
            const env = Math.sin(p * Math.PI);
            voidCore.scale.setScalar((0.35 + env * 1.45) * sc);
            voidCore.rotation.set(localT * 1.4, localT * 2.1, 0);
            cage.scale.setScalar((0.45 + env * 1.75) * sc);
            cage.rotation.set(-localT * 2.2, localT * 2.8, localT);

            wave.scale.setScalar((0.7 + ease * 13.5) * sc);
            waveMat.opacity = (1 - p) * 0.82;
            wave2.scale.setScalar((0.6 + ease * 9.5) * sc);
            wave2.rotation.z = localT * 2.2;
            cageMat.opacity = (1 - p) * 0.72;

            for (let i = 0; i < debris.length; i++) {
              const d = debris[i]!;
              const dt = localT;
              const px = d.vx * dt * sc;
              const pz = d.vz * dt * sc;
              let py = d.vy * dt - 0.5 * 13.5 * dt * dt;
              if (py < -0.3) {
                py = -0.3 + Math.abs(py + 0.3) * 0.35;
              }
              d.mesh.position.set(px, py, pz);
              d.mesh.rotation.set(dt * 4.5 + i, dt * 3.8, dt * 2.5);
              d.mesh.scale.setScalar(Math.max(0.01, (1 - p * 0.75) * 1.15 * sc));
            }
          },
        };
      }

      case 'awakeningBeam':
      case 'barrageClash':
      case 'hitSparks':
      case 'skyRift':
      default: {
        const isBeam = ev.type === 'awakeningBeam';
        const beamMat1 = glowMat(ev.color, 1.85, 0.78);
        const beamMat2 = glowMat(ev.secondaryColor ?? 0x3ef0ff, 1.75, 0.58);
        const startVec = new THREE.Vector3(ox, oy + 1.5, oz);
        const endVec = new THREE.Vector3(tx, ty + 1.8, tz);
        const dist = Math.max(1, startVec.distanceTo(endVec));

        if (isBeam) {
          const coreGeo = new THREE.CylinderGeometry(0.24 * sc, 0.32 * sc, dist, 12, 1, true);
          coreGeo.rotateX(Math.PI / 2);
          const core = new THREE.Mesh(coreGeo, beamMat1);
          const outerGeo = new THREE.CylinderGeometry(0.52 * sc, 0.68 * sc, dist, 12, 1, true);
          outerGeo.rotateX(Math.PI / 2);
          const outer = new THREE.Mesh(outerGeo, beamMat2);
          group.add(core, outer);
          group.position.copy(startVec).lerp(endVec, 0.5);
          group.lookAt(endVec);
          return {
            event: ev,
            group,
            updateFn: (localT, p) => {
              const env = Math.sin(p * Math.PI);
              const pulse = 0.85 + Math.sin(localT * 38) * 0.2;
              core.scale.set(pulse * env, pulse * env, Math.min(1, p * 6));
              outer.scale.set(pulse * env * 1.15, pulse * env * 1.15, Math.min(1, p * 5));
              outer.rotation.z = localT * 9;
              beamMat1.opacity = env * 0.82;
              beamMat2.opacity = env * 0.45;
            },
          };
        }

        const sparks: THREE.Mesh[] = [];
        const sGeo = new THREE.BoxGeometry(0.14, 0.14, 0.95);
        for (let i = 0; i < 18; i++) {
          const m = new THREE.Mesh(sGeo, i % 2 === 0 ? beamMat1 : beamMat2);
          group.add(m);
          sparks.push(m);
        }
        group.position.set(ox, oy + 1.4, oz);
        return {
          event: ev,
          group,
          updateFn: (localT, p) => {
            const flash = Math.sin(p * Math.PI);
            for (let i = 0; i < sparks.length; i++) {
              const phi = (i / sparks.length) * Math.PI * 2 + localT * 6;
              const theta = ((i % 5) - 2) * 0.42;
              const r = (0.4 + ((localT * 7 + i * 0.37) % 1.0) * 3.4) * sc;
              const sp = sparks[i]!;
              sp.position.set(
                Math.cos(phi) * Math.cos(theta) * r,
                Math.sin(theta) * r,
                Math.sin(phi) * Math.cos(theta) * r,
              );
              sp.lookAt(sp.position.x * 2, sp.position.y * 2, sp.position.z * 2);
              sp.scale.setScalar(Math.max(0.05, flash * sc));
            }
            beamMat1.opacity = flash * 0.85;
            beamMat2.opacity = flash * 0.8;
          },
        };
      }
    }
  }

  public update(t: number, env: EnvironmentState): void {
    // 1. Update ambient atmospheric micro-voxel particle field
    const mat = this.ambientInstanced.material as THREE.MeshBasicMaterial;
    if (env.phase === 'dusk') {
      this.tempColor.setHex(0xffc966).multiplyScalar(2.0);
    } else if (env.phase === 'storm') {
      this.tempColor.setHex(0x8ec8ff).multiplyScalar(1.6);
    } else if (env.phase === 'apocalypse') {
      this.tempColor.setHex(0xff4a22).multiplyScalar(2.8);
    } else {
      this.tempColor.setHex(0xffe7a8).multiplyScalar(2.2);
    }
    mat.color.copy(this.tempColor);

    const isRain = env.phase === 'storm';
    const isEmber = env.phase === 'apocalypse';

    for (let i = 0; i < this.ambientCount; i++) {
      const sx = this.ambientSeeds[i * 4 + 0]!;
      const sy = this.ambientSeeds[i * 4 + 1]!;
      const sz = this.ambientSeeds[i * 4 + 2]!;
      const spd = this.ambientSeeds[i * 4 + 3]!;

      const px = (sx * 52 - 26) + Math.sin(t * 0.8 * spd + i) * (isRain ? 0.5 : 2.2);
      const pz = (sz * 52 - 26) + Math.cos(t * 0.7 * spd + i) * (isRain ? 0.5 : 2.2);
      let py: number;
      if (isRain) {
        py = 18 - ((t * 14 * spd + Math.abs(sy) * 18) % 18);
        this.dummy.scale.set(0.35, 5.2, 0.35);
        this.dummy.rotation.set(0.14, 0, -0.1);
      } else if (isEmber) {
        py = (t * 3.6 * spd + Math.abs(sy) * 18) % 18;
        this.dummy.scale.setScalar(0.8 + Math.sin(t * 6 + i) * 0.45);
        this.dummy.rotation.set(t * 2 + i, t * 3, 0);
      } else {
        py = 0.6 + ((Math.abs(sy) * 10 + t * 0.65 * spd) % 11) + Math.sin(t * 1.9 + i) * 0.5;
        this.dummy.scale.setScalar(0.75 + Math.sin(t * 4.5 + i) * 0.35);
        this.dummy.rotation.set(t + i, t * 1.2, 0);
      }
      this.dummy.position.set(px, py, pz);
      this.dummy.updateMatrix();
      this.ambientInstanced.setMatrixAt(i, this.dummy.matrix);
    }
    this.ambientInstanced.instanceMatrix.needsUpdate = true;

    // 2. Update deterministic combat VFX events
    for (let i = 0; i < this.items.length; i++) {
      const item = this.items[i]!;
      const localT = t - item.event.t;
      if (localT >= 0 && localT <= item.event.duration) {
        item.group.visible = true;
        item.updateFn(localT, localT / Math.max(0.001, item.event.duration));
      } else {
        item.group.visible = false;
      }
    }
  }
}
