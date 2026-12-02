import * as THREE from 'three';

export interface ProceduralPbrPack {
  matteBump: THREE.CanvasTexture;
  matteRoughness: THREE.CanvasTexture;
  metalBump: THREE.CanvasTexture;
  waterNormal: THREE.CanvasTexture;
  craterDecal: THREE.CanvasTexture;
}

let cachedPack: ProceduralPbrPack | null = null;

function createCanvas(size: number): [HTMLCanvasElement, CanvasRenderingContext2D | null] {
  const c = document.createElement('canvas');
  c.width = size;
  c.height = size;
  return [c, c.getContext('2d')];
}

/**
 * Generates 100% self-contained procedural PBR micro-bevel bump/roughness maps,
 * scrolling mountain-stream water texture, and impact scorch crater decals with
 * zero external asset downloads.
 */
export function getProceduralPbrPack(): ProceduralPbrPack {
  if (cachedPack) return cachedPack;

  // 1. Matte micro-voxel bevel + tactile stone/fabric micro-grain bump map
  const [mbC, mbCtx] = createCanvas(64);
  if (mbCtx) {
    mbCtx.fillStyle = '#c8c8c8';
    mbCtx.fillRect(0, 0, 64, 64);
    // Subtle dark micro-bevel border on each voxel face
    mbCtx.strokeStyle = '#686868';
    mbCtx.lineWidth = 4;
    mbCtx.strokeRect(2, 2, 60, 60);
    // Crisp inner highlight bevel
    mbCtx.strokeStyle = '#ececec';
    mbCtx.lineWidth = 2;
    mbCtx.strokeRect(5, 5, 54, 54);
    // Deterministic tactile noise specks
    for (let y = 6; y < 58; y += 2) {
      for (let x = 6; x < 58; x += 2) {
        const h = ((Math.imul(x, 374761393) + Math.imul(y, 668265263)) ^ 0x5bd1e995) >>> 0;
        const v = 185 + (h % 38);
        mbCtx.fillStyle = `rgb(${v},${v},${v})`;
        mbCtx.fillRect(x, y, 2, 2);
      }
    }
  }
  const matteBump = new THREE.CanvasTexture(mbC);
  matteBump.wrapS = THREE.RepeatWrapping;
  matteBump.wrapT = THREE.RepeatWrapping;

  // 2. Matte roughness variation map (slightly smoother on micro-bevel edge)
  const [mrC, mrCtx] = createCanvas(64);
  if (mrCtx) {
    mrCtx.fillStyle = '#d4d4d4';
    mrCtx.fillRect(0, 0, 64, 64);
    mrCtx.strokeStyle = '#a0a0a0';
    mrCtx.lineWidth = 5;
    mrCtx.strokeRect(2, 2, 60, 60);
  }
  const matteRoughness = new THREE.CanvasTexture(mrC);
  matteRoughness.wrapS = THREE.RepeatWrapping;
  matteRoughness.wrapT = THREE.RepeatWrapping;

  // 3. Brushed metallic armor micro-bevel + fine horizontal grain bump map
  const [mtC, mtCtx] = createCanvas(64);
  if (mtCtx) {
    mtCtx.fillStyle = '#dcdcdc';
    mtCtx.fillRect(0, 0, 64, 64);
    for (let y = 0; y < 64; y++) {
      const shade = 205 + ((y * 17) % 30);
      mtCtx.fillStyle = `rgb(${shade},${shade},${shade})`;
      mtCtx.fillRect(0, y, 64, 1);
    }
    mtCtx.strokeStyle = '#505050';
    mtCtx.lineWidth = 4;
    mtCtx.strokeRect(2, 2, 60, 60);
    mtCtx.strokeStyle = '#ffffff';
    mtCtx.lineWidth = 2;
    mtCtx.strokeRect(5, 5, 54, 54);
  }
  const metalBump = new THREE.CanvasTexture(mtC);
  metalBump.wrapS = THREE.RepeatWrapping;
  metalBump.wrapT = THREE.RepeatWrapping;

  // 4. Shimmering mountain stream water ripple bump/albedo map
  const [wC, wCtx] = createCanvas(128);
  if (wCtx) {
    const grd = wCtx.createLinearGradient(0, 0, 128, 128);
    grd.addColorStop(0, '#1f4e5e');
    grd.addColorStop(0.5, '#2b6c7d');
    grd.addColorStop(1, '#1a4252');
    wCtx.fillStyle = grd;
    wCtx.fillRect(0, 0, 128, 128);
    wCtx.strokeStyle = 'rgba(185, 240, 255, 0.35)';
    wCtx.lineWidth = 2;
    for (let i = 0; i < 20; i++) {
      const y = (i / 20) * 128;
      wCtx.beginPath();
      wCtx.moveTo(0, y);
      for (let x = 0; x <= 128; x += 16) {
        wCtx.lineTo(x, y + Math.sin((x / 128) * Math.PI * 2 + i) * 3.5);
      }
      wCtx.stroke();
    }
  }
  const waterNormal = new THREE.CanvasTexture(wC);
  waterNormal.wrapS = THREE.RepeatWrapping;
  waterNormal.wrapT = THREE.RepeatWrapping;
  waterNormal.repeat.set(6, 2);

  // 5. Ground impact scorch crater radial decal texture
  const [crC, crCtx] = createCanvas(256);
  if (crCtx) {
    crCtx.clearRect(0, 0, 256, 256);
    const rad = crCtx.createRadialGradient(128, 128, 10, 128, 128, 118);
    rad.addColorStop(0.0, 'rgba(12, 9, 10, 0.92)');
    rad.addColorStop(0.45, 'rgba(28, 18, 16, 0.72)');
    rad.addColorStop(0.75, 'rgba(54, 34, 24, 0.28)');
    rad.addColorStop(1.0, 'rgba(0, 0, 0, 0)');
    crCtx.fillStyle = rad;
    crCtx.beginPath();
    crCtx.arc(128, 128, 118, 0, Math.PI * 2);
    crCtx.fill();

    // Jagged radial stress cracks
    crCtx.strokeStyle = 'rgba(255, 110, 42, 0.65)';
    crCtx.lineWidth = 3;
    for (let i = 0; i < 10; i++) {
      const a = (i / 10) * Math.PI * 2 + (i % 2) * 0.12;
      crCtx.beginPath();
      crCtx.moveTo(128, 128);
      for (let step = 1; step <= 5; step++) {
        const r = step * 21;
        crCtx.lineTo(
          128 + Math.cos(a + Math.sin(step * 2.5 + i) * 0.18) * r,
          128 + Math.sin(a + Math.cos(step * 2.3 + i) * 0.18) * r,
        );
      }
      crCtx.stroke();
    }
  }
  const craterDecal = new THREE.CanvasTexture(crC);

  cachedPack = {
    matteBump,
    matteRoughness,
    metalBump,
    waterNormal,
    craterDecal,
  };
  return cachedPack;
}
