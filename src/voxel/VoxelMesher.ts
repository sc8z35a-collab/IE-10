import * as THREE from 'three';
import { getProceduralPbrPack } from './ProceduralTextures';

export type VoxelMaterialKind = 'matte' | 'metal' | 'emissive' | 'translucent';

export interface VoxelCell {
  r: number;
  g: number;
  b: number;
  kind: VoxelMaterialKind;
}

export interface BuiltVoxelGroup {
  group: THREE.Group;
  emissiveMaterial: THREE.MeshBasicMaterial | null;
  translucentMaterial: THREE.MeshStandardMaterial | null;
  voxelCount: number;
  triangleCount: number;
}

const FACE_DEFS = [
  {
    dir: [1, 0, 0] as const,
    corners: [
      [1, 0, 0],
      [1, 1, 0],
      [1, 1, 1],
      [1, 0, 1],
    ] as const,
    uAxis: [0, 1, 0] as const,
    vAxis: [0, 0, 1] as const,
    shade: 0.92,
  },
  {
    dir: [-1, 0, 0] as const,
    corners: [
      [0, 0, 1],
      [0, 1, 1],
      [0, 1, 0],
      [0, 0, 0],
    ] as const,
    uAxis: [0, 1, 0] as const,
    vAxis: [0, 0, -1] as const,
    shade: 0.88,
  },
  {
    dir: [0, 1, 0] as const,
    corners: [
      [0, 1, 1],
      [1, 1, 1],
      [1, 1, 0],
      [0, 1, 0],
    ] as const,
    uAxis: [1, 0, 0] as const,
    vAxis: [0, 0, -1] as const,
    shade: 1.0,
  },
  {
    dir: [0, -1, 0] as const,
    corners: [
      [0, 0, 0],
      [1, 0, 0],
      [1, 0, 1],
      [0, 0, 1],
    ] as const,
    uAxis: [1, 0, 0] as const,
    vAxis: [0, 0, 1] as const,
    shade: 0.68,
  },
  {
    dir: [0, 0, 1] as const,
    corners: [
      [1, 0, 1],
      [1, 1, 1],
      [0, 1, 1],
      [0, 0, 1],
    ] as const,
    uAxis: [-1, 0, 0] as const,
    vAxis: [0, 1, 0] as const,
    shade: 0.96,
  },
  {
    dir: [0, 0, -1] as const,
    corners: [
      [0, 0, 0],
      [0, 1, 0],
      [1, 1, 0],
      [1, 0, 0],
    ] as const,
    uAxis: [1, 0, 0] as const,
    vAxis: [0, 1, 0] as const,
    shade: 0.84,
  },
] as const;

const AO_TABLE = [0.52, 0.72, 0.88, 1.0] as const;
const tempColor = new THREE.Color();

function hash3(x: number, y: number, z: number): number {
  let n = Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(z, 2147483647);
  n = (n ^ (n >>> 13)) >>> 0;
  n = Math.imul(n, 1274126177) >>> 0;
  return ((n ^ (n >>> 16)) >>> 0) / 4294967295;
}

/**
 * Sparse 3D micro-voxel sculpting grid with face-culling, corner AO baking,
 * micro-bevel color richness, and PBR material bucket merging.
 */
export class VoxelGrid {
  private readonly cells = new Map<string, VoxelCell>();
  private readonly coords = new Map<string, [number, number, number]>();

  private key(x: number, y: number, z: number): string {
    return `${x},${y},${z}`;
  }

  public get size(): number {
    return this.cells.size;
  }

  public set(
    x: number,
    y: number,
    z: number,
    hexColor: number,
    kind: VoxelMaterialKind = 'matte',
    variation = 0.035,
  ): void {
    const ix = Math.round(x);
    const iy = Math.round(y);
    const iz = Math.round(z);
    tempColor.setHex(hexColor);
    const jitter = variation > 0 ? 1 + (hash3(ix, iy, iz) - 0.5) * 2 * variation : 1;
    const r = Math.min(1, Math.max(0, tempColor.r * jitter));
    const g = Math.min(1, Math.max(0, tempColor.g * jitter));
    const b = Math.min(1, Math.max(0, tempColor.b * jitter));
    const k = this.key(ix, iy, iz);
    this.cells.set(k, { r, g, b, kind });
    this.coords.set(k, [ix, iy, iz]);
  }

  public setSym(
    x: number,
    y: number,
    z: number,
    hexColor: number,
    kind: VoxelMaterialKind = 'matte',
    variation = 0.035,
  ): void {
    this.set(x, y, z, hexColor, kind, variation);
    if (Math.round(x) !== 0) {
      this.set(-x, y, z, hexColor, kind, variation);
    }
  }

  public remove(x: number, y: number, z: number): void {
    const k = this.key(Math.round(x), Math.round(y), Math.round(z));
    this.cells.delete(k);
    this.coords.delete(k);
  }

  public has(x: number, y: number, z: number): boolean {
    return this.cells.has(this.key(x, y, z));
  }

  public get(x: number, y: number, z: number): VoxelCell | undefined {
    return this.cells.get(this.key(x, y, z));
  }

  public box(
    x0: number,
    y0: number,
    z0: number,
    x1: number,
    y1: number,
    z1: number,
    hexColor: number,
    kind: VoxelMaterialKind = 'matte',
    variation = 0.035,
  ): void {
    const minX = Math.round(Math.min(x0, x1));
    const maxX = Math.round(Math.max(x0, x1));
    const minY = Math.round(Math.min(y0, y1));
    const maxY = Math.round(Math.max(y0, y1));
    const minZ = Math.round(Math.min(z0, z1));
    const maxZ = Math.round(Math.max(z0, z1));
    for (let x = minX; x <= maxX; x++) {
      for (let y = minY; y <= maxY; y++) {
        for (let z = minZ; z <= maxZ; z++) {
          this.set(x, y, z, hexColor, kind, variation);
        }
      }
    }
  }

  public clearBox(x0: number, y0: number, z0: number, x1: number, y1: number, z1: number): void {
    const minX = Math.round(Math.min(x0, x1));
    const maxX = Math.round(Math.max(x0, x1));
    const minY = Math.round(Math.min(y0, y1));
    const maxY = Math.round(Math.max(y0, y1));
    const minZ = Math.round(Math.min(z0, z1));
    const maxZ = Math.round(Math.max(z0, z1));
    for (let x = minX; x <= maxX; x++) {
      for (let y = minY; y <= maxY; y++) {
        for (let z = minZ; z <= maxZ; z++) {
          this.remove(x, y, z);
        }
      }
    }
  }

  public ellipsoid(
    cx: number,
    cy: number,
    cz: number,
    rx: number,
    ry: number,
    rz: number,
    hexColor: number,
    kind: VoxelMaterialKind = 'matte',
    variation = 0.035,
  ): void {
    const minX = Math.floor(cx - rx);
    const maxX = Math.ceil(cx + rx);
    const minY = Math.floor(cy - ry);
    const maxY = Math.ceil(cy + ry);
    const minZ = Math.floor(cz - rz);
    const maxZ = Math.ceil(cz + rz);
    for (let x = minX; x <= maxX; x++) {
      for (let y = minY; y <= maxY; y++) {
        for (let z = minZ; z <= maxZ; z++) {
          const dx = (x - cx) / Math.max(0.001, rx);
          const dy = (y - cy) / Math.max(0.001, ry);
          const dz = (z - cz) / Math.max(0.001, rz);
          if (dx * dx + dy * dy + dz * dz <= 1.02) {
            this.set(x, y, z, hexColor, kind, variation);
          }
        }
      }
    }
  }

  public cylinderY(
    cx: number,
    y0: number,
    y1: number,
    cz: number,
    rx: number,
    rz: number,
    hexColor: number,
    kind: VoxelMaterialKind = 'matte',
    variation = 0.035,
  ): void {
    const minY = Math.round(Math.min(y0, y1));
    const maxY = Math.round(Math.max(y0, y1));
    const minX = Math.floor(cx - rx);
    const maxX = Math.ceil(cx + rx);
    const minZ = Math.floor(cz - rz);
    const maxZ = Math.ceil(cz + rz);
    for (let y = minY; y <= maxY; y++) {
      for (let x = minX; x <= maxX; x++) {
        for (let z = minZ; z <= maxZ; z++) {
          const dx = (x - cx) / Math.max(0.001, rx);
          const dz = (z - cz) / Math.max(0.001, rz);
          if (dx * dx + dz * dz <= 1.03) {
            this.set(x, y, z, hexColor, kind, variation);
          }
        }
      }
    }
  }

  private isOccluding(x: number, y: number, z: number): boolean {
    const cell = this.get(x, y, z);
    return cell !== undefined && cell.kind !== 'translucent';
  }

  private cornerAO(
    vx: number,
    vy: number,
    vz: number,
    dx: number,
    dy: number,
    dz: number,
    suX: number,
    suY: number,
    suZ: number,
    svX: number,
    svY: number,
    svZ: number,
  ): number {
    const nx = vx + dx;
    const ny = vy + dy;
    const nz = vz + dz;
    const s1 = this.isOccluding(nx + suX, ny + suY, nz + suZ) ? 1 : 0;
    const s2 = this.isOccluding(nx + svX, ny + svY, nz + svZ) ? 1 : 0;
    const cr = this.isOccluding(nx + suX + svX, ny + suY + svY, nz + suZ + svZ) ? 1 : 0;
    const level = s1 && s2 ? 0 : 3 - (s1 + s2 + cr);
    return AO_TABLE[level] ?? 1.0;
  }

  public buildMeshes(
    voxelSize: number,
    options?: {
      pivot?: [number, number, number];
      castShadow?: boolean;
      receiveShadow?: boolean;
      emissiveBoost?: number;
      translucentOpacity?: number;
    },
  ): BuiltVoxelGroup {
    const pivotX = options?.pivot?.[0] ?? 0;
    const pivotY = options?.pivot?.[1] ?? 0;
    const pivotZ = options?.pivot?.[2] ?? 0;
    const castShadow = options?.castShadow ?? true;
    const receiveShadow = options?.receiveShadow ?? true;
    const emissiveBoost = options?.emissiveBoost ?? 2.4;
    const translucentOpacity = options?.translucentOpacity ?? 0.56;

    interface Bucket {
      pos: number[];
      norm: number[];
      uv: number[];
      col: number[];
      idx: number[];
    }

    const buckets: Record<VoxelMaterialKind, Bucket> = {
      matte: { pos: [], norm: [], uv: [], col: [], idx: [] },
      metal: { pos: [], norm: [], uv: [], col: [], idx: [] },
      emissive: { pos: [], norm: [], uv: [], col: [], idx: [] },
      translucent: { pos: [], norm: [], uv: [], col: [], idx: [] },
    };

    const quadUvs: readonly [number, number][] = [
      [0, 0],
      [0, 1],
      [1, 1],
      [1, 0],
    ];

    for (const [k, cell] of this.cells.entries()) {
      const coord = this.coords.get(k);
      if (!coord) continue;
      const [vx, vy, vz] = coord;
      const bucket = buckets[cell.kind];
      const isEmissive = cell.kind === 'emissive';

      for (const face of FACE_DEFS) {
        const [dx, dy, dz] = face.dir;
        const neighbor = this.get(vx + dx, vy + dy, vz + dz);
        if (neighbor) {
          if (cell.kind === 'translucent') {
            if (neighbor.kind === 'translucent') continue;
          } else if (neighbor.kind !== 'translucent') {
            continue;
          }
        }

        const baseVertex = bucket.pos.length / 3;
        const aos: [number, number, number, number] = [1, 1, 1, 1];

        for (let i = 0; i < 4; i++) {
          const corner = face.corners[i]!;
          const cx = corner[0];
          const cy = corner[1];
          const cz = corner[2];
          bucket.pos.push(
            (vx + cx - pivotX) * voxelSize,
            (vy + cy - pivotY) * voxelSize,
            (vz + cz - pivotZ) * voxelSize,
          );
          bucket.norm.push(dx, dy, dz);
          const qUv = quadUvs[i]!;
          bucket.uv.push(qUv[0], qUv[1]);

          let shade = 1.0;
          if (!isEmissive) {
            const relX = cx - 0.5;
            const relY = cy - 0.5;
            const relZ = cz - 0.5;
            const signU =
              relX * face.uAxis[0] + relY * face.uAxis[1] + relZ * face.uAxis[2] >= 0 ? 1 : -1;
            const signV =
              relX * face.vAxis[0] + relY * face.vAxis[1] + relZ * face.vAxis[2] >= 0 ? 1 : -1;
            const ao = this.cornerAO(
              vx,
              vy,
              vz,
              dx,
              dy,
              dz,
              face.uAxis[0] * signU,
              face.uAxis[1] * signU,
              face.uAxis[2] * signU,
              face.vAxis[0] * signV,
              face.vAxis[1] * signV,
              face.vAxis[2] * signV,
            );
            aos[i] = ao;
            shade = ao * face.shade;
          }

          const mult = isEmissive ? emissiveBoost : shade;
          bucket.col.push(cell.r * mult, cell.g * mult, cell.b * mult);
        }

        // Flip triangulation diagonal to eliminate AO interpolation artifacts
        if (aos[0] + aos[2] > aos[1] + aos[3]) {
          bucket.idx.push(
            baseVertex,
            baseVertex + 1,
            baseVertex + 2,
            baseVertex,
            baseVertex + 2,
            baseVertex + 3,
          );
        } else {
          bucket.idx.push(
            baseVertex + 1,
            baseVertex + 2,
            baseVertex + 3,
            baseVertex + 1,
            baseVertex + 3,
            baseVertex,
          );
        }
      }
    }

    const group = new THREE.Group();
    let emissiveMaterial: THREE.MeshBasicMaterial | null = null;
    let translucentMaterial: THREE.MeshStandardMaterial | null = null;
    let triangleCount = 0;

    // Only attach CanvasTexture PBR maps in browser DOM environments (keeps headless Node Vitest fast)
    const pbr = typeof document !== 'undefined' ? getProceduralPbrPack() : null;

    const createMesh = (kind: VoxelMaterialKind): void => {
      const b = buckets[kind];
      if (b.idx.length === 0) return;

      const geo = new THREE.BufferGeometry();
      geo.setAttribute('position', new THREE.Float32BufferAttribute(b.pos, 3));
      geo.setAttribute('normal', new THREE.Float32BufferAttribute(b.norm, 3));
      geo.setAttribute('uv', new THREE.Float32BufferAttribute(b.uv, 2));
      geo.setAttribute('color', new THREE.Float32BufferAttribute(b.col, 3));
      geo.setIndex(b.idx);
      geo.computeBoundingSphere();

      triangleCount += b.idx.length / 3;

      let mat: THREE.Material;
      if (kind === 'matte') {
        mat = new THREE.MeshStandardMaterial({
          vertexColors: true,
          roughness: 0.8,
          metalness: 0.06,
          bumpMap: pbr?.matteBump ?? null,
          bumpScale: 0.018,
          roughnessMap: pbr?.matteRoughness ?? null,
        });
      } else if (kind === 'metal') {
        mat = new THREE.MeshStandardMaterial({
          vertexColors: true,
          roughness: 0.24,
          metalness: 0.88,
          bumpMap: pbr?.metalBump ?? null,
          bumpScale: 0.022,
        });
      } else if (kind === 'emissive') {
        emissiveMaterial = new THREE.MeshBasicMaterial({
          vertexColors: true,
          toneMapped: false,
        });
        mat = emissiveMaterial;
      } else {
        translucentMaterial = new THREE.MeshStandardMaterial({
          vertexColors: true,
          roughness: 0.16,
          metalness: 0.35,
          transparent: true,
          opacity: translucentOpacity,
          depthWrite: false,
        });
        mat = translucentMaterial;
      }

      const mesh = new THREE.Mesh(geo, mat);
      mesh.castShadow = castShadow && kind !== 'translucent';
      mesh.receiveShadow = receiveShadow && kind !== 'emissive';
      group.add(mesh);
    };

    createMesh('matte');
    createMesh('metal');
    createMesh('emissive');
    createMesh('translucent');

    return {
      group,
      emissiveMaterial,
      translucentMaterial,
      voxelCount: this.cells.size,
      triangleCount,
    };
  }
}
