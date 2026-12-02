import * as THREE from 'three';
import { VoxelGrid } from './VoxelMesher';
import type { CharacterSpec } from './CharacterCatalog';

export interface SpringSegment {
  pivot: THREE.Group;
  baseRotX: number;
  baseRotZ: number;
  rotX: number;
  rotZ: number;
  velX: number;
  velZ: number;
}

export interface StandRig {
  root: THREE.Group;
  bodyPivot: THREE.Group;
  torso: THREE.Group;
  head: THREE.Group;
  leftShoulder: THREE.Group;
  leftForearm: THREE.Group;
  rightShoulder: THREE.Group;
  rightForearm: THREE.Group;
  leftHandTip: THREE.Object3D;
  rightHandTip: THREE.Object3D;
  extraLeftShoulder: THREE.Group | null;
  extraRightShoulder: THREE.Group | null;
  halo: THREE.Group | null;
  drillLeft: THREE.Group | null;
  drillRight: THREE.Group | null;
  barrageGroup: THREE.Group;
  barrageFists: THREE.Group[];
  auraRing: THREE.Mesh;
  emissiveMaterials: THREE.MeshBasicMaterial[];
  baseGlowColor: THREE.Color;
}

export interface CharacterRig {
  spec: CharacterSpec;
  root: THREE.Group;
  pelvis: THREE.Group;
  torso: THREE.Group;
  head: THREE.Group;
  leftBrow: THREE.Object3D;
  rightBrow: THREE.Object3D;
  leftShoulder: THREE.Group;
  leftForearm: THREE.Group;
  rightShoulder: THREE.Group;
  rightForearm: THREE.Group;
  leftHandTip: THREE.Object3D;
  rightHandTip: THREE.Object3D;
  leftHip: THREE.Group;
  leftShin: THREE.Group;
  rightHip: THREE.Group;
  rightShin: THREE.Group;
  springSegments: SpringSegment[];
  stand: StandRig;
  auraBase: THREE.Mesh;
  afterimages: THREE.Mesh[];
  emissiveMaterials: THREE.MeshBasicMaterial[];
  prevWorldPos: THREE.Vector3;
  velocity: THREE.Vector3;
  totalVoxels: number;
}

const VOX = 0.052; // ~38-44 micro-voxels tall => ~2.0–2.3m high heroic proportions

let sharedAuraSealTex: THREE.CanvasTexture | null = null;
function getAuraSealTexture(): THREE.CanvasTexture {
  if (sharedAuraSealTex) return sharedAuraSealTex;
  const c = document.createElement('canvas');
  c.width = 256;
  c.height = 256;
  const ctx = c.getContext('2d');
  if (ctx) {
    ctx.clearRect(0, 0, 256, 256);
    const rad = ctx.createRadialGradient(128, 128, 36, 128, 128, 124);
    rad.addColorStop(0.0, 'rgba(255,255,255,0)');
    rad.addColorStop(0.55, 'rgba(255,255,255,0.08)');
    rad.addColorStop(0.76, 'rgba(255,255,255,0.68)');
    rad.addColorStop(0.86, 'rgba(255,255,255,0.22)');
    rad.addColorStop(1.0, 'rgba(255,255,255,0)');
    ctx.fillStyle = rad;
    ctx.beginPath();
    ctx.arc(128, 128, 124, 0, Math.PI * 2);
    ctx.fill();

    ctx.strokeStyle = 'rgba(255,255,255,0.85)';
    ctx.lineWidth = 3;
    ctx.beginPath();
    ctx.arc(128, 128, 96, 0, Math.PI * 2);
    ctx.stroke();

    ctx.lineWidth = 1.8;
    ctx.beginPath();
    ctx.arc(128, 128, 78, 0, Math.PI * 2);
    ctx.stroke();

    for (let i = 0; i < 12; i++) {
      const a = (i / 12) * Math.PI * 2;
      ctx.beginPath();
      ctx.moveTo(128 + Math.cos(a) * 78, 128 + Math.sin(a) * 78);
      ctx.lineTo(128 + Math.cos(a) * 106, 128 + Math.sin(a) * 106);
      ctx.stroke();
    }
  }
  sharedAuraSealTex = new THREE.CanvasTexture(c);
  return sharedAuraSealTex;
}

function buildPart(
  grid: VoxelGrid,
  voxelSize: number,
  pivot: [number, number, number],
  emissiveBucket: THREE.MeshBasicMaterial[],
  emissiveBoost = 2.4,
  translucentOpacity = 0.62,
): { group: THREE.Group; voxels: number } {
  const built = grid.buildMeshes(voxelSize, {
    pivot,
    castShadow: true,
    receiveShadow: true,
    emissiveBoost,
    translucentOpacity,
  });
  if (built.emissiveMaterial) {
    emissiveBucket.push(built.emissiveMaterial);
  }
  return { group: built.group, voxels: built.voxelCount };
}

function buildHeadGrid(spec: CharacterSpec): VoxelGrid {
  const g = new VoxelGrid();
  const p = spec.palette;

  // High-density sculpted 10x11x10 micro-voxel head
  g.box(-4, 0, -4, 4, 9, 4, p.skin, 'matte', 0.02);
  // Jaw taper for heroic anime silhouette
  g.clearBox(-4, 0, 4, -4, 1, 4);
  g.clearBox(4, 0, 4, 4, 1, 4);
  g.clearBox(-4, 0, -4, 4, 0, -4);
  // Subtle nose bridge & brow ridge
  g.box(0, 3, 5, 0, 4, 5, p.skin, 'matte', 0.01);
  g.box(-3, 6, 4, 3, 6, 4, p.hair, 'matte', 0.04);

  // Glowing expressive anime eyes (2x2 with sclera highlight)
  g.set(-2, 4, 4, 0xffffff, 'matte', 0);
  g.set(-3, 4, 4, p.eye, 'emissive', 0);
  g.set(-2, 5, 4, p.eye, 'emissive', 0);
  g.set(-3, 5, 4, p.eye, 'emissive', 0);

  g.set(2, 4, 4, 0xffffff, 'matte', 0);
  g.set(3, 4, 4, p.eye, 'emissive', 0);
  g.set(2, 5, 4, p.eye, 'emissive', 0);
  g.set(3, 5, 4, p.eye, 'emissive', 0);

  // Ears
  g.box(-5, 3, -1, -5, 5, 1, p.skin, 'matte', 0.02);
  g.box(5, 3, -1, 5, 5, 1, p.skin, 'matte', 0.02);

  // Base hair skullcap
  g.box(-5, 7, -5, 5, 10, 5, p.hair, 'matte', 0.045);
  g.box(-5, 2, -5, 5, 8, -4, p.hair, 'matte', 0.045);
  g.box(-5, 5, -4, -5, 8, 2, p.hair, 'matte', 0.045);
  g.box(5, 5, -4, 5, 8, 2, p.hair, 'matte', 0.045);

  // Signature Hair & Headgear per character
  switch (spec.hairStyle) {
    case 'spiky': {
      // Assault: dramatic swept-back silver spikes
      for (let i = -3; i <= 3; i += 2) {
        g.box(i, 10, -4, i, 13, 3, p.hair, 'matte', 0.05);
        g.box(i, 12, -6, i, 15, -2, p.hair, 'matte', 0.05);
      }
      g.box(-4, 8, 4, -2, 11, 6, p.hair, 'matte', 0.04);
      g.box(2, 9, 4, 4, 12, 6, p.hair, 'matte', 0.04);
      g.box(0, 10, 3, 0, 14, 5, p.hair, 'matte', 0.04);
      // Crimson headband jewel
      g.box(-4, 8, 5, 4, 8, 5, p.secondary, 'matte', 0.03);
      g.set(0, 8, 5, p.accent, 'metal', 0);
      break;
    }
    case 'windswept': {
      // Mention: stylish asymmetrical tactical bangs
      g.box(-5, 8, -5, 5, 11, 5, p.hair, 'matte', 0.04);
      g.box(-4, 6, 4, -1, 10, 5, p.hair, 'matte', 0.04);
      g.box(1, 9, 4, 5, 12, 6, p.hair, 'matte', 0.04);
      g.box(-3, 11, -3, 4, 13, 2, p.hair, 'matte', 0.04);
      g.box(-5, 7, 2, -5, 9, 4, p.accent, 'emissive', 0); // tactical comms earpiece
      break;
    }
    case 'maskTopknot': {
      // Nishimen: samurai lower half-mask + noble topknot
      g.box(-4, 0, 4, 4, 3, 5, p.secondary, 'metal', 0.02);
      g.box(-2, 1, 5, 2, 2, 5, p.accent, 'emissive', 0);
      g.box(-2, 11, -3, 2, 14, 1, p.hair, 'matte', 0.04);
      g.box(-1, 13, -6, 1, 15, -1, p.hair, 'matte', 0.04);
      g.box(-2, 12, -2, 2, 12, 0, p.trim, 'metal', 0.02);
      break;
    }
    case 'gogglesWild': {
      // Giiru: wild spiky brown hair + brass mining goggles on forehead
      for (let i = -4; i <= 4; i += 2) {
        g.box(i, 10, -5, i + 1, 13, 2, p.hair, 'matte', 0.06);
      }
      g.box(-5, 7, 4, 5, 9, 6, p.trim, 'metal', 0.03);
      g.box(-4, 8, 6, -1, 9, 6, p.accent, 'emissive', 0);
      g.box(1, 8, 6, 4, 9, 6, p.accent, 'emissive', 0);
      // Beard stubble
      g.box(-4, 0, 3, 4, 1, 4, p.hair, 'matte', 0.04);
      break;
    }
    case 'brimmedHat': {
      // Konikan: wide conical/brimmed arcane tactician hat with glowing brass sigil
      g.box(-8, 9, -8, 8, 10, 8, p.primary, 'matte', 0.04);
      g.box(-5, 11, -5, 5, 13, 5, p.primary, 'matte', 0.04);
      g.box(-3, 14, -3, 3, 16, 3, p.primary, 'matte', 0.04);
      g.box(-1, 17, -1, 1, 18, 1, p.accent, 'metal', 0.02);
      g.box(-5, 11, 5, 5, 11, 5, p.accent, 'metal', 0.02);
      g.box(-1, 11, 6, 1, 13, 6, p.trim, 'emissive', 0);
      break;
    }
    case 'longNoble': {
      // Maki Rui: long aristocratic crimson-black hair framing face + rose pin
      g.box(-5, 0, -5, -4, 9, 3, p.hair, 'matte', 0.04);
      g.box(4, 0, -5, 5, 9, 3, p.hair, 'matte', 0.04);
      g.box(-4, 8, 4, 2, 11, 5, p.hair, 'matte', 0.04);
      g.box(-3, 10, -4, 3, 12, 3, p.hair, 'matte', 0.04);
      g.set(4, 9, 5, p.accent, 'emissive', 0);
      break;
    }
    case 'slickGlasses': {
      // Soumei: sharp swept silver-blue hair + glowing rectangular analytical glasses
      g.box(-5, 8, -5, 5, 11, 4, p.hair, 'matte', 0.03);
      g.box(-3, 11, -3, 3, 12, 3, p.hair, 'matte', 0.03);
      g.box(-4, 4, 5, -1, 5, 5, p.accent, 'emissive', 0);
      g.box(1, 4, 5, 4, 5, 5, p.accent, 'emissive', 0);
      g.set(0, 5, 5, p.trim, 'metal', 0);
      break;
    }
    case 'hoodedVisor': {
      // Descry: deep assassin hood + glowing neon green single optic visor
      g.box(-6, 0, -6, 6, 11, 3, p.primary, 'matte', 0.04);
      g.box(-6, 9, -6, 6, 12, 6, p.primary, 'matte', 0.04);
      g.box(-5, 2, 3, -5, 10, 5, p.secondary, 'matte', 0.04);
      g.box(5, 2, 3, 5, 10, 5, p.secondary, 'matte', 0.04);
      g.box(-4, 4, 5, 4, 5, 5, 0x0b0e0c, 'metal', 0.02);
      g.box(-2, 4, 6, 2, 5, 6, p.accent, 'emissive', 0);
      break;
    }
    case 'twinTails': {
      // Meru Rika: rose-pink hair with gothic crown ribbon + side bangs
      g.box(-5, 3, -5, -4, 9, 4, p.hair, 'matte', 0.04);
      g.box(4, 3, -5, 5, 9, 4, p.hair, 'matte', 0.04);
      g.box(-4, 8, 4, 4, 10, 5, p.hair, 'matte', 0.04);
      g.box(-4, 10, -2, 4, 11, 2, p.trim, 'metal', 0.02);
      g.set(-5, 9, -1, p.accent, 'emissive', 0);
      g.set(5, 9, -1, p.accent, 'emissive', 0);
      break;
    }
    case 'hornedCrown': {
      // Memen: cracked obsidian sovereign mask + blazing crown horns
      g.box(-5, 0, -5, 5, 10, 5, p.primary, 'metal', 0.03);
      g.box(-4, 1, 5, 4, 8, 5, 0x16121a, 'metal', 0.02);
      // Glowing jagged destruction crack across mask
      g.set(-1, 7, 5, p.trim, 'emissive', 0);
      g.set(0, 6, 5, p.trim, 'emissive', 0);
      g.set(0, 5, 5, p.trim, 'emissive', 0);
      g.set(1, 4, 5, p.trim, 'emissive', 0);
      // Piercing white-red boss eyes
      g.box(-3, 4, 6, -2, 5, 6, p.eye, 'emissive', 0);
      g.box(2, 4, 6, 3, 5, 6, p.eye, 'emissive', 0);
      // Twin golden sovereign crown horns curving up
      g.box(-6, 9, -1, -5, 14, 1, p.accent, 'metal', 0.02);
      g.box(-7, 13, -1, -6, 17, 1, p.trim, 'emissive', 0);
      g.box(5, 9, -1, 6, 14, 1, p.accent, 'metal', 0);
      g.box(6, 13, -1, 7, 17, 1, p.trim, 'emissive', 0);
      g.box(-3, 10, 3, 3, 12, 4, p.accent, 'metal', 0.02);
      g.set(0, 13, 3, p.trim, 'emissive', 0);
      break;
    }
  }

  return g;
}

function buildTorsoGrid(spec: CharacterSpec): VoxelGrid {
  const g = new VoxelGrid();
  const p = spec.palette;
  const hw = Math.round(5 * spec.shoulderWidth);

  // Core sculpted torso (14 voxels high)
  g.box(-hw + 1, 0, -3, hw - 1, 13, 3, p.primary, 'matte', 0.035);
  // Broad heroic chest & high collar (JoJo-inspired tailored silhouette!)
  g.box(-hw, 7, -4, hw, 13, 4, p.primary, 'matte', 0.035);
  // Inner vest / lapel layer
  g.box(-2, 2, 4, 2, 12, 4, p.secondary, 'matte', 0.03);
  // Diagonal sash / emblem & metallic buttons
  g.box(-3, 9, 4, 3, 11, 4, p.secondary, 'matte', 0.03);
  g.set(0, 10, 5, p.accent, 'emissive', 0);
  g.box(-hw, 12, -4, hw, 15, -3, p.secondary, 'matte', 0.03); // high standing collar!
  g.box(-hw, 12, -3, -hw, 14, 2, p.secondary, 'matte', 0.03);
  g.box(hw, 12, -3, hw, 14, 2, p.secondary, 'matte', 0.03);

  // Metallic shoulder pauldrons
  g.box(-hw - 1, 11, -4, -hw + 1, 14, 4, p.accent, 'metal', 0.02);
  g.box(hw - 1, 11, -4, hw + 1, 14, 4, p.accent, 'metal', 0.02);

  // Belt + ornate buckle
  g.box(-hw + 1, 0, -4, hw - 1, 2, 4, p.trim, 'metal', 0.025);
  g.box(-1, 0, 5, 1, 2, 5, p.accent, 'emissive', 0);

  // Boss Memen extra rib-armor & glowing core fissure
  if (spec.id === 'memen') {
    g.box(-hw - 1, 8, -5, hw + 1, 14, 5, p.primary, 'metal', 0.02);
    g.box(-2, 5, 5, 2, 11, 5, p.accent, 'metal', 0.02);
    g.box(-1, 6, 6, 1, 10, 6, p.trim, 'emissive', 0);
  }

  return g;
}

function buildLimbGrid(
  w: number,
  h: number,
  d: number,
  mainColor: number,
  cuffColor: number,
  accentColor: number,
  isBoot = false,
  isGauntlet = false,
): VoxelGrid {
  const g = new VoxelGrid();
  const hx = Math.floor(w / 2);
  const hz = Math.floor(d / 2);
  g.box(-hx, -h, -hz, hx, 0, hz, mainColor, 'matte', 0.035);

  if (isGauntlet) {
    g.box(-hx - 1, -h, -hz - 1, hx + 1, -Math.floor(h * 0.45), hz + 1, cuffColor, 'metal', 0.025);
    g.box(-hx, -h + 1, hz + 1, hx, -h + 2, hz + 1, accentColor, 'emissive', 0);
  } else if (isBoot) {
    g.box(-hx, -h, -hz, hx, -Math.floor(h * 0.45), hz + 1, cuffColor, 'metal', 0.03);
    g.box(-hx, -h, hz + 1, hx, -h + 1, hz + 2, cuffColor, 'metal', 0.03);
    g.box(-hx, -Math.floor(h * 0.45), hz + 1, hx, -Math.floor(h * 0.45), hz + 1, accentColor, 'metal', 0.02);
  } else {
    g.box(-hx, -h, -hz, hx, -h + 1, hz, cuffColor, 'metal', 0.02);
  }

  return g;
}

function buildStandRig(spec: CharacterSpec): StandRig {
  const root = new THREE.Group();
  const bodyPivot = new THREE.Group();
  root.add(bodyPivot);
  const p = spec.palette;
  const s = spec.standScale;
  const vox = VOX * s;
  const emissiveMaterials: THREE.MeshBasicMaterial[] = [];

  // Stand Torso (sculpted muscular/geometric armored core)
  const torsoG = new VoxelGrid();
  torsoG.box(-5, 0, -3, 5, 13, 3, p.standBody, 'matte', 0.03);
  torsoG.box(-6, 6, -4, 6, 13, 4, p.standArmor, 'metal', 0.025);
  torsoG.box(-2, 4, 4, 2, 11, 5, p.standGlow, 'emissive', 0);
  torsoG.box(-7, 10, -4, -4, 15, 4, p.standArmor, 'metal', 0.02);
  torsoG.box(4, 10, -4, 7, 15, 4, p.standArmor, 'metal', 0.02);
  torsoG.box(-5, -5, -2, 5, 0, 2, p.standBody, 'translucent', 0.02); // ethereal tapering lower torso!
  torsoG.box(-3, -10, -1, 3, -5, 1, p.standGlow, 'translucent', 0.02);

  if (spec.standArchetype === 'opticStalker') {
    // Huge glowing optic eye embedded in chest
    torsoG.box(-3, 5, 5, 3, 10, 6, 0x0b120e, 'metal', 0.02);
    torsoG.box(-2, 6, 6, 2, 9, 6, p.standGlow, 'emissive', 0);
  } else if (spec.standArchetype === 'apocalypseFourArm') {
    // Memen's massive cracked obsidian ribs & blazing cataclysm furnace
    torsoG.box(-8, 6, -5, 8, 16, 5, p.standBody, 'metal', 0.02);
    torsoG.box(-4, 5, 5, 4, 14, 6, p.standArmor, 'metal', 0.02);
    torsoG.box(-2, 6, 6, 2, 13, 6, p.standGlow, 'emissive', 0);
    torsoG.box(-9, 13, -5, -5, 19, 5, p.standArmor, 'metal', 0.02);
    torsoG.box(5, 13, -5, 9, 19, 5, p.standArmor, 'metal', 0.02);
    torsoG.box(-8, 15, 5, -6, 18, 6, p.standGlow, 'emissive', 0);
    torsoG.box(6, 15, 5, 8, 18, 6, p.standGlow, 'emissive', 0);
  } else if (spec.standArchetype === 'thornSpire') {
    for (let y = 8; y <= 16; y += 3) {
      torsoG.box(-8, y, -1, -6, y + 2, 1, p.standGlow, 'emissive', 0);
      torsoG.box(6, y, -1, 8, y + 2, 1, p.standGlow, 'emissive', 0);
    }
  } else if (spec.standArchetype === 'prismGeometric') {
    // Floating geometric crystal wing fins
    torsoG.box(-12, 8, -4, -8, 17, -2, p.standGlow, 'translucent', 0);
    torsoG.box(8, 8, -4, 12, 17, -2, p.standGlow, 'translucent', 0);
    torsoG.box(-10, 10, -3, -9, 15, -3, p.standGlow, 'emissive', 0);
    torsoG.box(9, 10, -3, 10, 15, -3, p.standGlow, 'emissive', 0);
  } else if (spec.standArchetype === 'samuraiHorizon') {
    // Twin jade deflector barrier plates on shoulders
    torsoG.box(-10, 6, -3, -8, 15, 3, p.standArmor, 'metal', 0.02);
    torsoG.box(8, 6, -3, 10, 15, 3, p.standArmor, 'metal', 0.02);
    torsoG.box(-9, 8, 3, -9, 13, 3, p.standGlow, 'emissive', 0);
    torsoG.box(9, 8, 3, 9, 13, 3, p.standGlow, 'emissive', 0);
  }

  const torsoBuilt = buildPart(torsoG, vox, [0, 6, 0], emissiveMaterials, 2.8, 0.52);
  const torso = new THREE.Group();
  torso.add(torsoBuilt.group);
  bodyPivot.add(torso);

  // Stand Head (iconic masked/helmed Stand face!)
  const headG = new VoxelGrid();
  headG.box(-4, 0, -4, 4, 8, 4, p.standBody, 'metal', 0.025);
  headG.box(-4, 6, -4, 4, 10, 5, p.standArmor, 'metal', 0.02);
  // Fierce glowing Stand visor/eyes
  headG.box(-3, 4, 4, -1, 5, 5, p.standGlow, 'emissive', 0);
  headG.box(1, 4, 4, 3, 5, 5, p.standGlow, 'emissive', 0);
  // Archetype crest/crown
  if (spec.standArchetype === 'knightBrawler' || spec.standArchetype === 'samuraiHorizon') {
    headG.box(-1, 10, 3, 1, 14, 5, p.standArmor, 'metal', 0.02);
    headG.box(-5, 9, 2, -3, 13, 4, p.standGlow, 'emissive', 0);
    headG.box(3, 9, 2, 5, 13, 4, p.standGlow, 'emissive', 0);
  } else if (spec.standArchetype === 'chronoClockwork') {
    headG.box(-4, 10, -4, 4, 12, 4, p.standArmor, 'metal', 0.02);
    headG.box(-2, 13, -2, 2, 16, 2, p.standArmor, 'metal', 0.02);
    headG.box(-1, 17, -1, 1, 19, 1, p.standGlow, 'emissive', 0);
  } else if (spec.standArchetype === 'apocalypseFourArm') {
    headG.box(-6, 9, -2, -4, 16, 2, p.standArmor, 'metal', 0.02);
    headG.box(4, 9, -2, 6, 16, 2, p.standArmor, 'metal', 0.02);
    headG.box(-2, 10, 3, 2, 17, 5, p.standGlow, 'emissive', 0);
  } else if (spec.standArchetype === 'moltenSerenade') {
    for (let x = -4; x <= 4; x += 2) {
      headG.box(x, 10, 2, x, 13, 4, p.standGlow, 'emissive', 0);
    }
  } else {
    headG.box(-1, 9, -3, 1, 13, 4, p.standGlow, 'emissive', 0);
  }

  const headBuilt = buildPart(headG, vox, [0, 0, 0], emissiveMaterials, 3.0);
  const head = new THREE.Group();
  head.position.set(0, (spec.standArchetype === 'apocalypseFourArm' ? 11 : 8) * vox, 0);
  head.add(headBuilt.group);
  torso.add(head);

  // Stand Arms
  const makeStandArm = (side: -1 | 1, yOffsetVox: number, isDrill: boolean) => {
    const sh = new THREE.Group();
    const xDist = (spec.standArchetype === 'apocalypseFourArm' ? 10 : 7.5) * vox;
    sh.position.set(side * xDist, yOffsetVox * vox, 0);

    const upperG = new VoxelGrid();
    upperG.box(-2, -7, -2, 2, 1, 2, p.standBody, 'metal', 0.02);
    upperG.box(-3, -2, -3, 3, 2, 3, p.standArmor, 'metal', 0.02);
    sh.add(buildPart(upperG, vox, [0, 0, 0], emissiveMaterials, 2.6).group);

    const fore = new THREE.Group();
    fore.position.set(0, -7 * vox, 0);
    sh.add(fore);

    let drillGroup: THREE.Group | null = null;
    if (isDrill) {
      // Giiru's Giant Spinning Voxel Drill!
      const dg = new VoxelGrid();
      dg.cylinderY(0, -4, 0, 0, 3.5, 3.5, p.standArmor, 'metal', 0.02);
      dg.cylinderY(0, -8, -4, 0, 2.5, 2.5, p.standBody, 'metal', 0.02);
      dg.cylinderY(0, -12, -8, 0, 1.5, 1.5, p.standGlow, 'emissive', 0);
      dg.box(-1, -15, -1, 1, -12, 1, p.standGlow, 'emissive', 0);
      // Spiral ridges
      for (let i = 0; i < 10; i++) {
        const ang = i * 0.9;
        const r = 3.6 - i * 0.28;
        dg.set(Math.cos(ang) * r, -1 - i, Math.sin(ang) * r, p.standGlow, 'emissive', 0);
      }
      drillGroup = new THREE.Group();
      drillGroup.add(buildPart(dg, vox, [0, 0, 0], emissiveMaterials, 3.0).group);
      fore.add(drillGroup);
    } else {
      const foreG = new VoxelGrid();
      foreG.box(-3, -9, -3, 3, 0, 3, p.standArmor, 'metal', 0.025);
      foreG.box(-3, -9, 2, 3, -6, 4, p.standGlow, 'emissive', 0); // blazing power knuckles!
      fore.add(buildPart(foreG, vox, [0, 0, 0], emissiveMaterials, 3.0).group);
    }

    torso.add(sh);
    return { sh, fore, drillGroup };
  };

  const isDrill = spec.standArchetype === 'drillTitan';
  const left = makeStandArm(-1, spec.standArchetype === 'apocalypseFourArm' ? 9 : 6, isDrill);
  const right = makeStandArm(1, spec.standArchetype === 'apocalypseFourArm' ? 9 : 6, isDrill);

  // Extra lower arms for Memen's 4-armed Apocalypse Memento!
  let extraLeftShoulder: THREE.Group | null = null;
  let extraRightShoulder: THREE.Group | null = null;
  if (spec.standArchetype === 'apocalypseFourArm') {
    const exL = makeStandArm(-1, 3, false);
    const exR = makeStandArm(1, 3, false);
    exL.sh.position.z = -1.8 * vox;
    exR.sh.position.z = -1.8 * vox;
    extraLeftShoulder = exL.sh;
    extraRightShoulder = exR.sh;
  }

  // Stand Rotating Halo / Gear Ring / Destruction Monolith Ring
  let halo: THREE.Group | null = null;
  if (
    spec.standArchetype === 'apocalypseFourArm' ||
    spec.standArchetype === 'chronoClockwork' ||
    spec.standArchetype === 'aeroResonance' ||
    spec.standArchetype === 'prismGeometric'
  ) {
    const hg = new VoxelGrid();
    const radius = spec.standArchetype === 'apocalypseFourArm' ? 15 : 10;
    const count = spec.standArchetype === 'apocalypseFourArm' ? 12 : 8;
    for (let i = 0; i < count; i++) {
      const a = (i / count) * Math.PI * 2;
      const hx = Math.round(Math.cos(a) * radius);
      const hy = Math.round(Math.sin(a) * radius);
      hg.box(hx - 1, hy - 1, -1, hx + 1, hy + 1, 1, p.standArmor, 'metal', 0.02);
      hg.set(hx, hy, 2, p.standGlow, 'emissive', 0);
    }
    halo = new THREE.Group();
    halo.position.set(0, 7 * vox, -7 * vox);
    halo.add(buildPart(hg, vox, [0, 0, 0], emissiveMaterials, 3.2).group);
    torso.add(halo);
  }

  // Super-Speed Barrage Arm Fan (8 translucent glowing fist-trails for JoJo-style ORA/MUDA rushes!)
  const barrageGroup = new THREE.Group();
  barrageGroup.position.set(0, 5 * vox, 5 * vox);
  barrageGroup.visible = false;
  const barrageFists: THREE.Group[] = [];
  const fistGeo = new THREE.BoxGeometry(vox * 4.2, vox * 4.2, vox * 8.5);
  const fistMat = new THREE.MeshBasicMaterial({
    color: new THREE.Color(p.standGlow).multiplyScalar(2.4),
    transparent: true,
    opacity: 0.72,
    toneMapped: false,
    blending: THREE.AdditiveBlending,
    depthWrite: false,
  });
  for (let i = 0; i < 8; i++) {
    const fHolder = new THREE.Group();
    const m = new THREE.Mesh(fistGeo, fistMat);
    fHolder.add(m);
    barrageGroup.add(fHolder);
    barrageFists.push(fHolder);
  }
  torso.add(barrageGroup);

  // Ground/Floating Stand Energy Seal Ring
  const auraRing = new THREE.Mesh(
    new THREE.PlaneGeometry(2.1 * s, 2.1 * s),
    new THREE.MeshBasicMaterial({
      map: getAuraSealTexture(),
      color: new THREE.Color(p.standGlow).multiplyScalar(1.45),
      side: THREE.DoubleSide,
      transparent: true,
      opacity: 0.48,
      toneMapped: false,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
    }),
  );
  auraRing.rotation.x = -Math.PI / 2;
  auraRing.position.y = 0.05;
  root.add(auraRing);

  const leftHandTip = new THREE.Object3D();
  leftHandTip.position.set(0, -9 * vox, 0);
  left.fore.add(leftHandTip);

  const rightHandTip = new THREE.Object3D();
  rightHandTip.position.set(0, -9 * vox, 0);
  right.fore.add(rightHandTip);

  return {
    root,
    bodyPivot,
    torso,
    head,
    leftShoulder: left.sh,
    leftForearm: left.fore,
    rightShoulder: right.sh,
    rightForearm: right.fore,
    leftHandTip,
    rightHandTip,
    extraLeftShoulder,
    extraRightShoulder,
    halo,
    drillLeft: left.drillGroup,
    drillRight: right.drillGroup,
    barrageGroup,
    barrageFists,
    auraRing,
    emissiveMaterials,
    baseGlowColor: new THREE.Color(p.standGlow),
  };
}

/**
 * Builds a high-density articulated micro-voxel character rig (~38-44 voxels tall)
 * complete with spring-physics cape/scarf/hair chains, afterimage shells, and a
 * full articulated voxel Stand entity.
 */
export function buildCharacterRig(spec: CharacterSpec): CharacterRig {
  const root = new THREE.Group();
  root.name = `char_${spec.id}`;
  const s = spec.heightScale;
  const vox = VOX * s;
  const p = spec.palette;
  const emissiveMaterials: THREE.MeshBasicMaterial[] = [];
  let totalVoxels = 0;

  const pelvis = new THREE.Group();
  pelvis.position.set(0, 17 * vox, 0);
  root.add(pelvis);

  // Torso
  const torso = new THREE.Group();
  const torsoBuilt = buildPart(buildTorsoGrid(spec), vox, [0, 0, 0], emissiveMaterials, 2.5);
  totalVoxels += torsoBuilt.voxels;
  torso.add(torsoBuilt.group);
  pelvis.add(torso);

  // Head
  const head = new THREE.Group();
  head.position.set(0, 14.5 * vox, 0);
  const headBuilt = buildPart(buildHeadGrid(spec), vox, [0, 0, 0], emissiveMaterials, 2.8);
  totalVoxels += headBuilt.voxels;
  head.add(headBuilt.group);
  torso.add(head);

  // Articulated Arms
  const armOffsetX = (Math.round(5 * spec.shoulderWidth) + 2) * vox;
  const isGiiru = spec.id === 'giiru';

  const makeArm = (side: -1 | 1) => {
    const sh = new THREE.Group();
    sh.position.set(side * armOffsetX, 12.2 * vox, 0);
    const upG = buildLimbGrid(3, 6, 3, p.primary, p.secondary, p.accent, false, false);
    const upBuilt = buildPart(upG, vox, [0, 0, 0], emissiveMaterials);
    totalVoxels += upBuilt.voxels;
    sh.add(upBuilt.group);

    const fore = new THREE.Group();
    fore.position.set(0, -6.5 * vox, 0);
    const foG = buildLimbGrid(
      isGiiru ? 4 : 3,
      6,
      isGiiru ? 4 : 3,
      p.secondary,
      isGiiru ? p.accent : p.trim,
      p.accent,
      false,
      isGiiru || spec.id === 'assault' || spec.id === 'memen',
    );
    const foBuilt = buildPart(foG, vox, [0, 0, 0], emissiveMaterials);
    totalVoxels += foBuilt.voxels;
    fore.add(foBuilt.group);

    sh.add(fore);
    torso.add(sh);
    return { sh, fore };
  };

  const leftArm = makeArm(-1);
  const rightArm = makeArm(1);

  // Articulated Legs
  const makeLeg = (side: -1 | 1) => {
    const hip = new THREE.Group();
    hip.position.set(side * 2.5 * vox, 0, 0);
    const thG = buildLimbGrid(4, 8, 4, p.primary, p.secondary, p.accent, false, false);
    const thBuilt = buildPart(thG, vox, [0, 0, 0], emissiveMaterials);
    totalVoxels += thBuilt.voxels;
    hip.add(thBuilt.group);

    const shin = new THREE.Group();
    shin.position.set(0, -8.2 * vox, 0);
    const shG = buildLimbGrid(4, 8, 4, p.primary, p.trim, p.accent, true, false);
    const shBuilt = buildPart(shG, vox, [0, 0, 0], emissiveMaterials);
    totalVoxels += shBuilt.voxels;
    shin.add(shBuilt.group);

    hip.add(shin);
    pelvis.add(hip);
    return { hip, shin };
  };

  const leftLeg = makeLeg(-1);
  const rightLeg = makeLeg(1);

  // Spring-damper secondary motion chains (Capes, Scarves, Twin-tails)
  const springSegments: SpringSegment[] = [];
  if (spec.hasCape) {
    let parentObj: THREE.Object3D = torso;
    const segCount = spec.id === 'memen' ? 4 : 3;
    const capeW = spec.id === 'memen' ? 6 : 4;
    for (let i = 0; i < segCount; i++) {
      const piv = new THREE.Group();
      piv.position.set(0, i === 0 ? 12.5 * vox : -5.5 * vox, i === 0 ? -4.2 * vox : 0);
      const cg = new VoxelGrid();
      cg.box(-capeW, -5, -1, capeW, 0, 0, i === segCount - 1 ? p.secondary : p.primary, 'matte', 0.04);
      if (i === segCount - 1) {
        cg.box(-capeW, -5, 0, capeW, -5, 0, p.accent, 'metal', 0.02);
      }
      const built = buildPart(cg, vox, [0, 0, 0], emissiveMaterials);
      totalVoxels += built.voxels;
      piv.add(built.group);
      parentObj.add(piv);
      parentObj = piv;
      springSegments.push({
        pivot: piv,
        baseRotX: 0.16 + i * 0.05,
        baseRotZ: 0,
        rotX: 0.16,
        rotZ: 0,
        velX: 0,
        velZ: 0,
      });
    }
  } else if (spec.hasScarf) {
    let parentObj: THREE.Object3D = torso;
    for (let i = 0; i < 3; i++) {
      const piv = new THREE.Group();
      piv.position.set(i === 0 ? 1.5 * vox : 0, i === 0 ? 13 * vox : -4.5 * vox, i === 0 ? -4.2 * vox : 0);
      const sg = new VoxelGrid();
      sg.box(-1, -4, -1, 1, 0, 0, i === 2 ? p.accent : p.secondary, 'matte', 0.03);
      const built = buildPart(sg, vox, [0, 0, 0], emissiveMaterials);
      totalVoxels += built.voxels;
      piv.add(built.group);
      parentObj.add(piv);
      parentObj = piv;
      springSegments.push({
        pivot: piv,
        baseRotX: 0.25,
        baseRotZ: 0.08,
        rotX: 0.25,
        rotZ: 0.08,
        velX: 0,
        velZ: 0,
      });
    }
  }

  // Twin-tail spring hair for Meru Rika
  if (spec.hairStyle === 'twinTails') {
    for (const side of [-1, 1] as const) {
      let parentObj: THREE.Object3D = head;
      for (let i = 0; i < 2; i++) {
        const piv = new THREE.Group();
        piv.position.set(i === 0 ? side * 5.2 * vox : 0, i === 0 ? 7.5 * vox : -5.5 * vox, i === 0 ? -1.5 * vox : 0);
        const tg = new VoxelGrid();
        tg.box(-1, -5, -1, 1, 0, 1, p.hair, 'matte', 0.04);
        const built = buildPart(tg, vox, [0, 0, 0], emissiveMaterials);
        totalVoxels += built.voxels;
        piv.add(built.group);
        parentObj.add(piv);
        parentObj = piv;
        springSegments.push({
          pivot: piv,
          baseRotX: 0.14,
          baseRotZ: side * -0.22,
          rotX: 0.14,
          rotZ: side * -0.22,
          velX: 0,
          velZ: 0,
        });
      }
    }
  }

  // Character ground aura seal ring
  const auraBase = new THREE.Mesh(
    new THREE.PlaneGeometry(1.9 * s, 1.9 * s),
    new THREE.MeshBasicMaterial({
      map: getAuraSealTexture(),
      color: new THREE.Color(p.standGlow).multiplyScalar(1.4),
      side: THREE.DoubleSide,
      transparent: true,
      opacity: 0,
      toneMapped: false,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
    }),
  );
  auraBase.rotation.x = -Math.PI / 2;
  auraBase.position.y = 0.04;
  root.add(auraBase);

  // Superhuman speed afterimage shells (used heavily by Assault & Mention!)
  const afterimages: THREE.Mesh[] = [];
  const ghostGeo = new THREE.BoxGeometry(0.65 * s, 1.85 * s, 0.42 * s);
  for (let i = 0; i < 3; i++) {
    const ghostMat = new THREE.MeshBasicMaterial({
      color: new THREE.Color(p.standGlow).multiplyScalar(1.8),
      transparent: true,
      opacity: 0,
      toneMapped: false,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
    });
    const ghost = new THREE.Mesh(ghostGeo, ghostMat);
    ghost.visible = false;
    afterimages.push(ghost);
  }

  // Dynamic expressive voxel eyebrows (animated per combat action in RigAnimator!)
  const browGeo = new THREE.BoxGeometry(2.6 * vox, 0.75 * vox, 0.7 * vox);
  const browMat = new THREE.MeshStandardMaterial({
    color: p.hair,
    roughness: 0.75,
    metalness: 0.08,
  });
  const leftBrow = new THREE.Mesh(browGeo, browMat);
  leftBrow.position.set(-2.3 * vox, 6.4 * vox, 4.7 * vox);
  const rightBrow = new THREE.Mesh(browGeo, browMat);
  rightBrow.position.set(2.3 * vox, 6.4 * vox, 4.7 * vox);
  // Hide external eyebrows on fully masked/visored characters (Memen & Descry)
  if (spec.hairStyle === 'hornedCrown' || spec.hairStyle === 'hoodedVisor') {
    leftBrow.visible = false;
    rightBrow.visible = false;
  }
  head.add(leftBrow, rightBrow);

  const leftHandTip = new THREE.Object3D();
  leftHandTip.position.set(0, -6.2 * vox, 0);
  leftArm.fore.add(leftHandTip);

  const rightHandTip = new THREE.Object3D();
  rightHandTip.position.set(0, -6.2 * vox, 0);
  rightArm.fore.add(rightHandTip);

  // Dedicated Articulated Voxel Stand!
  const stand = buildStandRig(spec);
  stand.root.visible = false;

  return {
    spec,
    root,
    pelvis,
    torso,
    head,
    leftBrow,
    rightBrow,
    leftShoulder: leftArm.sh,
    leftForearm: leftArm.fore,
    rightShoulder: rightArm.sh,
    rightForearm: rightArm.fore,
    leftHandTip,
    rightHandTip,
    leftHip: leftLeg.hip,
    leftShin: leftLeg.shin,
    rightHip: rightLeg.hip,
    rightShin: rightLeg.shin,
    springSegments,
    stand,
    auraBase,
    afterimages,
    emissiveMaterials,
    prevWorldPos: new THREE.Vector3(),
    velocity: new THREE.Vector3(),
    totalVoxels,
  };
}
