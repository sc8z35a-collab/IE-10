import * as THREE from 'three';
import { VoxelGrid } from './VoxelMesher';
import { getProceduralPbrPack } from './ProceduralTextures';

export interface DestructibleChunk {
  mesh: THREE.Object3D;
  restPos: THREE.Vector3;
  restRot: THREE.Euler;
  liftPos: THREE.Vector3;
  spinAxis: THREE.Vector3;
  spinSpeed: number;
  threshold: number; // destructionLevel at which chunk rips loose
}

export interface VillageSceneAssets {
  root: THREE.Group;
  destructibleChunks: DestructibleChunk[];
  lanternLights: THREE.PointLight[];
  fissureMesh: THREE.Mesh;
  skyRiftGroup: THREE.Group;
  godRaysGroup: THREE.Group;
  trees: THREE.Object3D[];
  streamMesh: THREE.Mesh;
  streamTexture: THREE.CanvasTexture;
  shimenawaGroup: THREE.Group;
  toriiFractureWing: THREE.Group;
  autumnLeaves: THREE.InstancedMesh;
  leafSeeds: Float32Array;
  lightningBolts: THREE.Group[];
  totalVoxels: number;
}

function seededRand(seed: number): () => number {
  let s = seed >>> 0;
  return () => {
    s = (Math.imul(s, 1664525) + 1013904223) >>> 0;
    return s / 4294967296;
  };
}

function buildToriiGate(): { group: THREE.Group; voxels: number } {
  const g = new VoxelGrid();
  const vermilion = 0xb5241b;
  const darkWood = 0x1b1718;
  const gold = 0xdba948;
  const stone = 0x4b4e54;

  // Stone pillar bases
  g.box(-12, 0, -2, -8, 4, 2, stone, 'matte', 0.06);
  g.box(8, 0, -2, 12, 4, 2, stone, 'matte', 0.06);
  // Twin tall pillars
  g.cylinderY(-10, 4, 28, 0, 1.8, 1.8, vermilion, 'matte', 0.03);
  g.cylinderY(10, 4, 28, 0, 1.8, 1.8, vermilion, 'matte', 0.03);
  // Lower tie beam (nuki)
  g.box(-15, 22, -1, 15, 24, 1, vermilion, 'matte', 0.03);
  g.box(-10, 22, -2, -10, 24, 2, darkWood, 'matte', 0.02);
  g.box(10, 22, -2, 10, 24, 2, darkWood, 'matte', 0.02);
  // Upper lintel (kasagi) with graceful upward curving tips
  g.box(-17, 28, -2, 17, 30, 2, vermilion, 'matte', 0.03);
  g.box(-19, 30, -2, 19, 32, 2, darkWood, 'matte', 0.03);
  g.box(-21, 31, -2, -18, 33, 2, darkWood, 'matte', 0.03);
  g.box(18, 31, -2, 21, 33, 2, darkWood, 'matte', 0.03);
  // Central shrine plaque with golden rune glow
  g.box(-2, 24, -2, 2, 28, 2, darkWood, 'metal', 0.02);
  g.box(-1, 25, 2, 1, 27, 2, gold, 'emissive', 0);

  const built = g.buildMeshes(0.28, { pivot: [0, 0, 0], emissiveBoost: 2.2 });
  return { group: built.group, voxels: built.voxelCount };
}

function buildAncientShrine(): { group: THREE.Group; voxels: number } {
  const g = new VoxelGrid();
  const stone = 0x52565c;
  const mossStone = 0x405445;
  const darkWood = 0x2a1f1c;
  const vermilion = 0x9e251d;
  const plaster = 0xd9d0be;
  const tile = 0x242833;
  const glow = 0xffb648;
  const gold = 0xd9a84c;

  // Raised stone foundation & steps
  g.box(-18, 0, -12, 18, 5, 10, stone, 'matte', 0.07);
  g.box(-18, 4, -12, 18, 5, 10, mossStone, 'matte', 0.08);
  g.box(-6, 0, 10, 6, 4, 12, stone, 'matte', 0.06);
  g.box(-6, 0, 12, 6, 2, 14, stone, 'matte', 0.06);
  g.box(-6, 0, 14, 6, 1, 16, stone, 'matte', 0.06);

  // Main sanctuary hall
  g.box(-13, 6, -9, 13, 18, 6, plaster, 'matte', 0.04);
  // Exposed timber pillars & vermilion trim
  for (let x = -13; x <= 13; x += 6) {
    g.box(x, 6, 6, x + 1, 19, 7, darkWood, 'matte', 0.03);
    g.box(x, 6, -9, x + 1, 19, -8, darkWood, 'matte', 0.03);
  }
  g.box(-14, 17, -10, 14, 19, 8, vermilion, 'matte', 0.03);
  // Glowing shoji entrance sanctuary light
  g.box(-4, 7, 6, 4, 15, 6, glow, 'emissive', 0.04);
  g.box(-4, 11, 7, 4, 11, 7, darkWood, 'matte', 0);
  g.box(0, 7, 7, 0, 15, 7, darkWood, 'matte', 0);

  // Stepped curving Japanese tiled roof
  for (let layer = 0; layer < 9; layer++) {
    const w = 19 - layer * 1.4;
    const d = 12 - layer * 0.9;
    g.box(-w, 19 + layer, -d, w, 19 + layer, d, tile, 'matte', 0.05);
  }
  // Golden ridge beam & shachihoko finials
  g.box(-10, 28, -1, 10, 29, 1, gold, 'metal', 0.02);
  g.box(-11, 29, -1, -9, 32, 1, gold, 'metal', 0.02);
  g.box(9, 29, -1, 11, 32, 1, gold, 'metal', 0.02);

  const built = g.buildMeshes(0.32, { pivot: [0, 0, 0], emissiveBoost: 2.0 });
  return { group: built.group, voxels: built.voxelCount };
}

function buildVillageHouse(variant: number): { group: THREE.Group; voxels: number } {
  const g = new VoxelGrid();
  const stone = 0x4e5157;
  const wood = variant % 2 === 0 ? 0x38281f : 0x2c201b;
  const plaster = 0xcfc5b2;
  const roof = variant % 2 === 0 ? 0x272c36 : 0x322b26;
  const warmGlow = 0xffae45;

  g.box(-10, 0, -8, 10, 2, 8, stone, 'matte', 0.06);
  g.box(-9, 3, -7, 9, 13, 7, plaster, 'matte', 0.05);
  // Corner timber framing
  g.box(-9, 3, -7, -8, 14, -6, wood, 'matte', 0.04);
  g.box(8, 3, -7, 9, 14, -6, wood, 'matte', 0.04);
  g.box(-9, 3, 6, -8, 14, 7, wood, 'matte', 0.04);
  g.box(8, 3, 6, 9, 14, 7, wood, 'matte', 0.04);
  g.box(-9, 8, -7, 9, 9, 7, wood, 'matte', 0.03);

  // Shoji lantern window
  g.box(-3, 5, 7, 3, 10, 7, warmGlow, 'emissive', 0.05);
  g.box(0, 5, 8, 0, 10, 8, wood, 'matte', 0);

  // Pitched Japanese gable roof
  for (let y = 0; y < 8; y++) {
    const extZ = 10 - y;
    const extX = 12 - Math.floor(y * 0.35);
    g.box(-extX, 13 + y, -extZ, extX, 13 + y, extZ, roof, 'matte', 0.06);
  }
  g.box(-11, 21, -1, 11, 21, 1, 0x454c59, 'matte', 0.04);

  const built = g.buildMeshes(0.3, { pivot: [0, 0, 0], emissiveBoost: 1.75 });
  return { group: built.group, voxels: built.voxelCount };
}

function buildStoneLantern(): { group: THREE.Group; voxels: number } {
  const g = new VoxelGrid();
  const stone = 0x5c6066;
  const moss = 0x3b5240;
  const flame = 0xffbc4a;

  g.box(-2, 0, -2, 2, 1, 2, stone, 'matte', 0.07);
  g.box(-1, 2, -1, 1, 6, 1, stone, 'matte', 0.06);
  g.box(-2, 7, -2, 2, 7, 2, moss, 'matte', 0.07);
  // Firebox with emissive paper core
  g.box(-1, 8, -1, 1, 10, 1, flame, 'emissive', 0.02);
  g.set(-2, 8, -2, stone, 'matte', 0.05);
  g.set(2, 8, -2, stone, 'matte', 0.05);
  g.set(-2, 8, 2, stone, 'matte', 0.05);
  g.set(2, 8, 2, stone, 'matte', 0.05);
  // Cap roof
  g.box(-3, 11, -3, 3, 11, 3, stone, 'matte', 0.07);
  g.box(-2, 12, -2, 2, 12, 2, moss, 'matte', 0.08);
  g.box(-1, 13, -1, 1, 14, 1, stone, 'matte', 0.06);

  const built = g.buildMeshes(0.2, { pivot: [0, 0, 0], emissiveBoost: 2.6 });
  return { group: built.group, voxels: built.voxelCount };
}

function buildCedarTree(heightTiers: number, rand: () => number): { group: THREE.Group; voxels: number } {
  const g = new VoxelGrid();
  const trunk = 0x3a261b;
  const leafDark = 0x1a3324;
  const leafMid = 0x254731;
  const leafTip = 0x335e3e;

  const trunkH = 7 + heightTiers * 3;
  g.cylinderY(0, 0, trunkH, 0, 1.3, 1.3, trunk, 'matte', 0.08);
  g.box(-2, 0, -2, 2, 2, 2, trunk, 'matte', 0.08);

  for (let tier = 0; tier < heightTiers; tier++) {
    const baseY = 6 + tier * 4;
    const rad = Math.max(2, 6 - tier * 0.9);
    const col = tier === 0 ? leafDark : tier === heightTiers - 1 ? leafTip : leafMid;
    for (let dy = 0; dy < 4; dy++) {
      const r = Math.max(1, rad - dy * 0.95);
      for (let x = -Math.ceil(r); x <= Math.ceil(r); x++) {
        for (let z = -Math.ceil(r); z <= Math.ceil(r); z++) {
          if (x * x + z * z <= r * r + (rand() - 0.35) * 1.4) {
            g.set(x, baseY + dy, z, col, 'matte', 0.07);
          }
        }
      }
    }
  }
  g.box(0, 6 + heightTiers * 4, 0, 0, 8 + heightTiers * 4, 0, leafTip, 'matte', 0.06);

  const built = g.buildMeshes(0.36, { pivot: [0, 0, 0] });
  return { group: built.group, voxels: built.voxelCount };
}

function buildDestructibleRockSlab(sizeClass: number, rand: () => number): { group: THREE.Group; voxels: number } {
  const g = new VoxelGrid();
  const rock = rand() > 0.4 ? 0x454952 : 0x393c45;
  const moss = 0x354d3b;
  const rx = 2 + Math.floor(rand() * 2) + sizeClass;
  const ry = 1 + Math.floor(rand() * 2) + sizeClass;
  const rz = 2 + Math.floor(rand() * 2) + sizeClass;

  g.ellipsoid(0, ry * 0.6, 0, rx, ry, rz, rock, 'matte', 0.09);
  if (rand() > 0.35) {
    g.box(-rx + 1, ry, -rz + 1, rx - 1, ry + 1, rz - 1, moss, 'matte', 0.08);
  }
  const built = g.buildMeshes(0.24, { pivot: [0, 0, 0] });
  return { group: built.group, voxels: built.voxelCount };
}

/**
 * Constructs the full voxel village outskirts sanctuary arena:
 * mossy courtyard, vermilion torii, ancient shrine, timber farmhouses,
 * flickering stone lanterns, encircling cedar forest, destructible voxel terrain chunks,
 * molten abyssal fissures, sky rift monument, and volumetric god-ray shafts.
 */
export function buildVillageScene(): VillageSceneAssets {
  const root = new THREE.Group();
  root.name = 'village_outskirts';
  const rand = seededRand(20261202);
  let totalVoxels = 0;

  // 1. Stepped Voxel Arena Ground & Surrounding Valley Terrain
  const groundG = new VoxelGrid();
  const radius = 32;
  for (let x = -radius; x <= radius; x++) {
    for (let z = -radius; z <= radius; z++) {
      const dist = Math.hypot(x, z);
      if (dist > radius) continue;

      let color = 0x2b3b29; // deep forest grass
      let h = 0;

      if (dist < 13) {
        // Sacred stone flagstone courtyard
        const checker = ((x + 100) % 2) ^ ((z + 100) % 2);
        color = checker ? 0x4e5259 : 0x44484f;
        if (Math.abs(dist - 9.5) < 0.7 || Math.abs(dist - 4.2) < 0.5) {
          color = 0x676b73; // carved stone rings
        }
      } else if (Math.abs(x) <= 2 && z < 16 && z > -24) {
        // Main shrine approach cobble path
        color = 0x555961;
      } else if (dist > 20) {
        // Sloping mountain embankment around village outskirts
        h = Math.min(5, Math.floor((dist - 20) * 0.42 + (Math.sin(x * 0.4) + Math.cos(z * 0.4)) * 0.6));
        color = h >= 3 ? 0x3b4047 : 0x283827;
      }

      groundG.set(x, h, z, color, 'matte', 0.065);
      if (h > 0) {
        for (let fy = 0; fy < h; fy++) {
          groundG.set(x, fy, z, 0x34302d, 'matte', 0.06);
        }
      }
    }
  }
  const builtGround = groundG.buildMeshes(1.15, { pivot: [0, 1, 0], castShadow: false, receiveShadow: true });
  totalVoxels += builtGround.voxelCount;
  root.add(builtGround.group);

  // 2. Glowing Molten Fissure Plane (hidden at y=-0.4 initially, rises during Memen's Act 4 Cataclysm!)
  const fissureCanvas = document.createElement('canvas');
  fissureCanvas.width = 512;
  fissureCanvas.height = 512;
  const fctx = fissureCanvas.getContext('2d');
  if (fctx) {
    fctx.clearRect(0, 0, 512, 512);
    fctx.strokeStyle = '#ff441f';
    fctx.lineWidth = 6;
    fctx.shadowColor = '#ffaa22';
    fctx.shadowBlur = 18;
    for (let i = 0; i < 14; i++) {
      const ang = (i / 14) * Math.PI * 2 + (i % 3) * 0.14;
      fctx.beginPath();
      fctx.moveTo(256, 256);
      let cx = 256;
      let cy = 256;
      for (let s = 1; s <= 7; s++) {
        const r = s * 32;
        cx = 256 + Math.cos(ang + Math.sin(s * 2.1 + i) * 0.16) * r;
        cy = 256 + Math.sin(ang + Math.cos(s * 1.9 + i) * 0.16) * r;
        fctx.lineTo(cx, cy);
      }
      fctx.stroke();
    }
    const grd = fctx.createRadialGradient(256, 256, 8, 256, 256, 95);
    grd.addColorStop(0, 'rgba(255, 220, 120, 0.95)');
    grd.addColorStop(0.5, 'rgba(255, 62, 24, 0.65)');
    grd.addColorStop(1, 'rgba(255, 40, 10, 0)');
    fctx.fillStyle = grd;
    fctx.beginPath();
    fctx.arc(256, 256, 95, 0, Math.PI * 2);
    fctx.fill();
  }
  const fissureTex = new THREE.CanvasTexture(fissureCanvas);
  const fissureMesh = new THREE.Mesh(
    new THREE.PlaneGeometry(24, 24),
    new THREE.MeshBasicMaterial({
      map: fissureTex,
      color: new THREE.Color(2.4, 1.3, 0.8),
      transparent: true,
      opacity: 0,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
      toneMapped: false,
    }),
  );
  fissureMesh.rotation.x = -Math.PI / 2;
  fissureMesh.position.y = 0.05;
  root.add(fissureMesh);

  // 3. Vermilion Shrine Torii Gate & Ancient Sanctuary Shrine
  const torii = buildToriiGate();
  totalVoxels += torii.voxels;
  torii.group.position.set(0, 0, -13.2);
  root.add(torii.group);

  const shrine = buildAncientShrine();
  totalVoxels += shrine.voxels;
  shrine.group.position.set(0, 0, -22.5);
  root.add(shrine.group);

  // 4. Flanking Ruined Village Outskirts Farmhouses
  const housePlacements: Array<{ x: number; z: number; rotY: number; variant: number }> = [
    { x: -18.5, z: -8.5, rotY: 0.58, variant: 0 },
    { x: 19.0, z: -7.5, rotY: -0.62, variant: 1 },
    { x: -20.5, z: 7.5, rotY: 1.28, variant: 1 },
    { x: 20.0, z: 8.5, rotY: -1.35, variant: 0 },
  ];
  for (const hp of housePlacements) {
    const h = buildVillageHouse(hp.variant);
    totalVoxels += h.voxels;
    h.group.position.set(hp.x, 0, hp.z);
    h.group.rotation.y = hp.rotY;
    root.add(h.group);
  }

  // 5. Stone Lanterns with Flickering Point Lights
  const lanternCoords: Array<[number, number]> = [
    [-5.5, -10.5],
    [5.5, -10.5],
    [-9.5, -2.5],
    [9.5, -2.5],
    [-6.5, 9.5],
    [6.5, 9.5],
  ];
  const lanternLights: THREE.PointLight[] = [];
  const lanternTemplate = buildStoneLantern();
  totalVoxels += lanternTemplate.voxels;
  lanternCoords.forEach(([lx, lz], idx) => {
    const clone = idx === 0 ? lanternTemplate.group : lanternTemplate.group.clone();
    clone.position.set(lx, 0, lz);
    root.add(clone);
    if (idx < 4) {
      // Keep real shadow-free warm point lights within mobile budget (4 lights)
      const light = new THREE.PointLight(0xff9c3b, 4.5, 16, 1.7);
      light.position.set(lx, 2.0, lz);
      root.add(light);
      lanternLights.push(light);
    }
  });

  // 6. Encircling Ancient Cedar Forest
  const trees: THREE.Object3D[] = [];
  const treeVariants = [
    buildCedarTree(3, rand),
    buildCedarTree(4, rand),
    buildCedarTree(5, rand),
  ];
  for (const tv of treeVariants) totalVoxels += tv.voxels;

  const treeCount = 34;
  for (let i = 0; i < treeCount; i++) {
    const angle = (i / treeCount) * Math.PI * 2 + (rand() - 0.5) * 0.14;
    // Leave open corridor right in front of the shrine entrance
    if (Math.abs(angle - Math.PI * 1.5) < 0.25) continue;
    const dist = 22.5 + rand() * 12.5;
    const tx = Math.cos(angle) * dist;
    const tz = Math.sin(angle) * dist;
    const base = treeVariants[i % treeVariants.length]!.group;
    const tree = base.clone();
    const scale = 0.85 + rand() * 0.55;
    tree.position.set(tx, dist > 26 ? 1.2 : 0, tz);
    tree.scale.setScalar(scale);
    tree.rotation.y = rand() * Math.PI * 2;
    root.add(tree);
    trees.push(tree);
  }

  // 7. Destructible Voxel Terrain Chunks & Ruin Pillars (ripped into anti-gravity orbit in Act 4!)
  const destructibleChunks: DestructibleChunk[] = [];
  const rockProtos = [
    buildDestructibleRockSlab(0, rand),
    buildDestructibleRockSlab(1, rand),
    buildDestructibleRockSlab(2, rand),
  ];
  for (const rp of rockProtos) totalVoxels += rp.voxels;

  for (let i = 0; i < 42; i++) {
    const ang = (i / 42) * Math.PI * 2 + (rand() - 0.5) * 0.25;
    const rad = 8.2 + rand() * 11.5;
    const rx = Math.cos(ang) * rad;
    const rz = Math.sin(ang) * rad;
    const chunk = rockProtos[i % rockProtos.length]!.group.clone();
    const restPos = new THREE.Vector3(rx, -0.15, rz);
    const restRot = new THREE.Euler(0, rand() * Math.PI * 2, 0);
    chunk.position.copy(restPos);
    chunk.rotation.copy(restRot);
    const liftHeight = 4.5 + rand() * 12.5;
    const liftRad = rad * (0.72 + rand() * 0.45);
    const liftPos = new THREE.Vector3(
      Math.cos(ang + 0.35) * liftRad,
      liftHeight,
      Math.sin(ang + 0.35) * liftRad,
    );
    root.add(chunk);
    destructibleChunks.push({
      mesh: chunk,
      restPos,
      restRot,
      liftPos,
      spinAxis: new THREE.Vector3(rand() - 0.5, rand() - 0.5, rand() - 0.5).normalize(),
      spinSpeed: 0.4 + rand() * 1.1,
      threshold: 0.12 + (i / 42) * 0.65,
    });
  }

  // 8. Memen's Apocalyptic Sky Rift Monument (activates in Act 4 overhead)
  const skyRiftGroup = new THREE.Group();
  skyRiftGroup.position.set(0, 20, -6);
  skyRiftGroup.visible = false;

  const riftCore = new THREE.Mesh(
    new THREE.RingGeometry(1.8, 9.5, 32),
    new THREE.MeshBasicMaterial({
      color: new THREE.Color(3.2, 0.45, 0.25),
      side: THREE.DoubleSide,
      transparent: true,
      opacity: 0.85,
      blending: THREE.AdditiveBlending,
      depthWrite: false,
      toneMapped: false,
    }),
  );
  riftCore.rotation.x = Math.PI * 0.42;
  skyRiftGroup.add(riftCore);

  const riftInner = new THREE.Mesh(
    new THREE.CircleGeometry(2.6, 24),
    new THREE.MeshBasicMaterial({
      color: new THREE.Color(0.05, 0.01, 0.03),
      side: THREE.DoubleSide,
    }),
  );
  riftInner.rotation.x = Math.PI * 0.42;
  riftInner.position.y = -0.05;
  skyRiftGroup.add(riftInner);

  const riftShardGeo = new THREE.BoxGeometry(0.9, 2.4, 0.9);
  const riftShardMat = new THREE.MeshBasicMaterial({
    color: new THREE.Color(2.8, 1.5, 0.4),
    toneMapped: false,
  });
  for (let i = 0; i < 16; i++) {
    const a = (i / 16) * Math.PI * 2;
    const shard = new THREE.Mesh(riftShardGeo, riftShardMat);
    shard.position.set(Math.cos(a) * 8.5, Math.sin(a * 2) * 1.2, Math.sin(a) * 8.5);
    shard.rotation.set(a, a * 0.7, 0.4);
    skyRiftGroup.add(shard);
  }
  root.add(skyRiftGroup);

  // 9. Volumetric-Style Feathered God-Ray Light Shafts (soft gradient, zero hard cone edges!)
  const godRaysGroup = new THREE.Group();
  const rayCanvas = document.createElement('canvas');
  rayCanvas.width = 128;
  rayCanvas.height = 256;
  const rctx = rayCanvas.getContext('2d');
  if (rctx) {
    rctx.clearRect(0, 0, 128, 256);
    const vGrd = rctx.createLinearGradient(0, 0, 0, 256);
    vGrd.addColorStop(0.0, 'rgba(255, 255, 255, 0.0)');
    vGrd.addColorStop(0.22, 'rgba(255, 255, 255, 0.55)');
    vGrd.addColorStop(0.65, 'rgba(255, 255, 255, 0.28)');
    vGrd.addColorStop(1.0, 'rgba(255, 255, 255, 0.0)');
    rctx.fillStyle = vGrd;
    rctx.fillRect(0, 0, 128, 256);
    // Horizontal soft feather mask
    rctx.globalCompositeOperation = 'destination-in';
    const hGrd = rctx.createLinearGradient(0, 0, 128, 0);
    hGrd.addColorStop(0.0, 'rgba(255,255,255,0)');
    hGrd.addColorStop(0.25, 'rgba(255,255,255,0.6)');
    hGrd.addColorStop(0.5, 'rgba(255,255,255,1)');
    hGrd.addColorStop(0.75, 'rgba(255,255,255,0.6)');
    hGrd.addColorStop(1.0, 'rgba(255,255,255,0)');
    rctx.fillStyle = hGrd;
    rctx.fillRect(0, 0, 128, 256);
  }
  const rayTex = new THREE.CanvasTexture(rayCanvas);
  const shaftGeo = new THREE.PlaneGeometry(9.5, 34);
  const shaftMat = new THREE.MeshBasicMaterial({
    map: rayTex,
    color: new THREE.Color(1.3, 0.95, 0.58),
    transparent: true,
    opacity: 0.14,
    blending: THREE.AdditiveBlending,
    depthWrite: false,
    side: THREE.DoubleSide,
    toneMapped: false,
  });
  const rayOffsets: Array<[number, number, number, number]> = [
    [-11, 14, -12, 0.1],
    [0, 15, -16, 0.0],
    [11, 14, -10, -0.15],
    [-6, 14, 2, 0.25],
    [7, 14, 3, -0.25],
  ];
  for (const [rx, ry, rz, yaw] of rayOffsets) {
    const planeA = new THREE.Mesh(shaftGeo, shaftMat);
    planeA.position.set(rx, ry, rz);
    planeA.rotation.set(0.12, yaw, -0.26);
    const planeB = new THREE.Mesh(shaftGeo, shaftMat);
    planeB.position.set(rx, ry, rz);
    planeB.rotation.set(0.12, yaw + Math.PI * 0.48, -0.26);
    godRaysGroup.add(planeA, planeB);
  }
  root.add(godRaysGroup);

  // 10. Flowing Mountain Stream & Curved Wooden Taiko Drum Bridge (Q7:A)
  const pbr = typeof document !== 'undefined' ? getProceduralPbrPack() : null;
  const streamTexture = pbr ? pbr.waterNormal : new THREE.CanvasTexture(document.createElement('canvas'));
  const streamMat = new THREE.MeshStandardMaterial({
    map: streamTexture,
    color: 0x3b8ca3,
    roughness: 0.14,
    metalness: 0.42,
    transparent: true,
    opacity: 0.86,
  });
  const streamMesh = new THREE.Mesh(new THREE.PlaneGeometry(46, 5.2), streamMat);
  streamMesh.rotation.x = -Math.PI / 2;
  streamMesh.position.set(0, 0.04, 15.2);
  streamMesh.receiveShadow = true;
  root.add(streamMesh);

  // Curved Wooden Taiko Drum Bridge spanning the mountain stream
  const bridgeG = new VoxelGrid();
  const bridgeWood = 0x5c3c24;
  const bridgeRed = 0xa8231a;
  const bridgeGold = 0xdba948;
  for (let z = -10; z <= 10; z++) {
    const archY = Math.round(Math.cos((z / 10) * Math.PI * 0.48) * 3.8);
    bridgeG.box(-5, archY, z, 5, archY, z, bridgeWood, 'matte', 0.05);
    // Vermilion bridge railings & bronze finial posts
    bridgeG.box(-6, archY, z, -6, archY + 3, z, bridgeRed, 'matte', 0.03);
    bridgeG.box(6, archY, z, 6, archY + 3, z, bridgeRed, 'matte', 0.03);
    if (z === -10 || z === 0 || z === 10) {
      bridgeG.box(-6, archY + 4, z, -6, archY + 5, z, bridgeGold, 'metal', 0.02);
      bridgeG.box(6, archY + 4, z, 6, archY + 5, z, bridgeGold, 'metal', 0.02);
    }
  }
  const builtBridge = bridgeG.buildMeshes(0.32, { pivot: [0, 0, 0] });
  totalVoxels += builtBridge.voxelCount;
  builtBridge.group.position.set(0, -0.08, 15.2);
  root.add(builtBridge.group);

  // 11. Pair of Sculpted Micro-Voxel Komainu Guardian Lion-Dog Statues flanking the Torii Gate!
  const buildKomainu = (mirror: -1 | 1): { group: THREE.Group; voxels: number } => {
    const kg = new VoxelGrid();
    const stone = 0x62676e;
    const moss = 0x3b5941;
    const eyeGlow = 0xffc44d;
    // Mossy stepped stone pedestal
    kg.box(-4, 0, -5, 4, 4, 5, stone, 'matte', 0.07);
    kg.box(-4, 4, -5, 4, 4, 5, moss, 'matte', 0.08);
    // Seated guardian lion body, proud chest, curly mane, curled tail
    kg.box(-2, 5, -3, 2, 10, 2, stone, 'matte', 0.06);
    kg.box(-2, 5, 2, -1, 10, 3, stone, 'matte', 0.05); // front legs
    kg.box(1, 5, 2, 2, 10, 3, stone, 'matte', 0.05);
    kg.box(-3, 9, -2, 3, 14, 3, stone, 'matte', 0.06); // sculpted lion mane
    kg.box(-2, 11, 2, 2, 14, 5, stone, 'matte', 0.05); // snout & jaw
    kg.set(-1, 13, 5, eyeGlow, 'emissive', 0);
    kg.set(1, 13, 5, eyeGlow, 'emissive', 0);
    kg.box(-1, 8, -5, 1, 13, -3, stone, 'matte', 0.07); // upright flame tail
    kg.set(mirror * 2, 15, 2, stone, 'matte', 0.05); // pointed ears
    kg.set(-mirror * 2, 15, 2, stone, 'matte', 0.05);
    const built = kg.buildMeshes(0.22, { pivot: [0, 0, 0], emissiveBoost: 1.65 });
    return { group: built.group, voxels: built.voxelCount };
  };
  const komainuL = buildKomainu(-1);
  totalVoxels += komainuL.voxels;
  komainuL.group.position.set(-4.6, 0, -11.4);
  komainuL.group.rotation.y = 0.28;
  root.add(komainuL.group);

  const komainuR = buildKomainu(1);
  totalVoxels += komainuR.voxels;
  komainuR.group.position.set(4.6, 0, -11.4);
  komainuR.group.rotation.y = -0.28;
  root.add(komainuR.group);

  // 12. Swaying Sacred Shimenawa Rope & Hanging White Paper Shide under Torii Gate!
  const shimenawaGroup = new THREE.Group();
  shimenawaGroup.position.set(0, 6.25, -13.15);
  const shimG = new VoxelGrid();
  const straw = 0xc7a35e;
  const paper = 0xf7f4eb;
  for (let x = -11; x <= 11; x++) {
    const sag = Math.round(Math.cos((x / 11) * Math.PI * 0.5) * -2.0);
    const thick = Math.abs(x) < 6 ? 1 : 0;
    shimG.box(x, sag - thick, 0, x, sag, 1, straw, 'matte', 0.06);
  }
  // 4 zigzag sacred paper shide pendants
  for (const sx of [-7, -2, 2, 7]) {
    shimG.set(sx, -2, 1, paper, 'matte', 0.01);
    shimG.set(sx + 1, -3, 1, paper, 'matte', 0.01);
    shimG.set(sx, -4, 1, paper, 'matte', 0.01);
    shimG.set(sx + 1, -5, 1, paper, 'matte', 0.01);
  }
  const builtShim = shimG.buildMeshes(0.24, { pivot: [0, 0, 0] });
  totalVoxels += builtShim.voxelCount;
  shimenawaGroup.add(builtShim.group);
  root.add(shimenawaGroup);

  // 13. Progressive Torii Gate Battle-Damage Fracture Wing (breaks loose in Act 4!)
  const fracG = new VoxelGrid();
  fracG.box(0, 0, -2, 8, 2, 2, 0xb5241b, 'matte', 0.04);
  fracG.box(1, 2, -2, 10, 4, 2, 0x1b1718, 'matte', 0.04);
  fracG.box(0, 0, 2, 3, 2, 2, 0xff4622, 'emissive', 0);
  const builtFrac = fracG.buildMeshes(0.28, { pivot: [0, 0, 0], emissiveBoost: 1.8 });
  totalVoxels += builtFrac.voxelCount;
  const toriiFractureWing = builtFrac.group;
  toriiFractureWing.position.set(3.2, 7.8, -13.2);
  toriiFractureWing.visible = false;
  root.add(toriiFractureWing);

  // 14. Drifting Autumn Maple Leaves (160 instanced crimson & gold leaves!)
  const leafCount = 160;
  const leafGeo = new THREE.BoxGeometry(0.18, 0.03, 0.14);
  const leafMat = new THREE.MeshStandardMaterial({ roughness: 0.65, metalness: 0.05 });
  const autumnLeaves = new THREE.InstancedMesh(leafGeo, leafMat, leafCount);
  autumnLeaves.frustumCulled = false;
  const leafSeeds = new Float32Array(leafCount * 4);
  const leafPalette = [new THREE.Color(0xc92c1d), new THREE.Color(0xe36222), new THREE.Color(0xe8a832)];
  for (let i = 0; i < leafCount; i++) {
    leafSeeds[i * 4 + 0] = rand() * 44 - 22;
    leafSeeds[i * 4 + 1] = rand() * 14 + 1;
    leafSeeds[i * 4 + 2] = rand() * 40 - 20;
    leafSeeds[i * 4 + 3] = 0.6 + rand() * 0.9;
    autumnLeaves.setColorAt(i, leafPalette[i % leafPalette.length]!);
  }
  if (autumnLeaves.instanceColor) autumnLeaves.instanceColor.needsUpdate = true;
  root.add(autumnLeaves);

  // 15. 3D Jagged Procedural Storm/Apocalypse Lightning Bolts
  const lightningBolts: THREE.Group[] = [];
  const boltCoords: Array<[number, number]> = [
    [-14, -15],
    [13, -14],
    [0, -18],
  ];
  const boltMat = new THREE.MeshBasicMaterial({
    color: new THREE.Color(1.7, 1.9, 2.4),
    toneMapped: false,
  });
  for (let b = 0; b < boltCoords.length; b++) {
    const [bx, bz] = boltCoords[b]!;
    const bg = new THREE.Group();
    let cx = bx;
    let cz = bz;
    for (let seg = 0; seg < 10; seg++) {
      const ny = 28 - seg * 2.7;
      const nx = cx + (rand() - 0.5) * 3.4;
      const nz = cz + (rand() - 0.5) * 2.2;
      const len = Math.hypot(nx - cx, 2.7, nz - cz);
      const piece = new THREE.Mesh(new THREE.BoxGeometry(0.22, len, 0.22), boltMat);
      piece.position.set((cx + nx) * 0.5, ny - 1.35, (cz + nz) * 0.5);
      piece.lookAt(nx, ny - 2.7, nz);
      piece.rotateX(Math.PI / 2);
      bg.add(piece);
      cx = nx;
      cz = nz;
    }
    bg.visible = false;
    root.add(bg);
    lightningBolts.push(bg);
  }

  return {
    root,
    destructibleChunks,
    lanternLights,
    fissureMesh,
    skyRiftGroup,
    godRaysGroup,
    trees,
    streamMesh,
    streamTexture,
    shimenawaGroup,
    toriiFractureWing,
    autumnLeaves,
    leafSeeds,
    lightningBolts,
    totalVoxels,
  };
}
