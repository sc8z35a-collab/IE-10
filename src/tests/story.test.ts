import { describe, expect, it } from 'vitest';
import { ALL_CHARACTER_IDS, CHARACTER_CATALOG } from '../voxel/CharacterCatalog';
import { VoxelGrid } from '../voxel/VoxelMesher';
import { evaluateCharacterTrack } from '../animation/RigAnimator';
import {
  CAMERA_SHOTS,
  CHARACTER_TRACKS,
  EYECATCH_CUES,
  STORY_ACTS,
  STORY_DURATION,
  SUBTITLE_CUES,
  VFX_EVENTS,
  evaluateVisualGrade,
  getActiveAct,
} from '../story/StoryTimeline';

describe('IE-10 Voxel Stand Story Integrity', () => {
  it('defines exact 360-second (6:00) 5-act timeline covering [0, 360] contiguously', () => {
    expect(STORY_DURATION).toBe(360);
    expect(STORY_ACTS).toHaveLength(5);
    expect(STORY_ACTS[0]?.start).toBe(0);
    expect(STORY_ACTS[STORY_ACTS.length - 1]?.end).toBe(360);
    for (let i = 1; i < STORY_ACTS.length; i++) {
      expect(STORY_ACTS[i]!.start).toBe(STORY_ACTS[i - 1]!.end);
    }
    expect(getActiveAct(0).index).toBe(0);
    expect(getActiveAct(359.9).index).toBe(4);
  });

  it('includes all 10 required characters with distinct Stands and Eye-Catch intros', () => {
    const requiredNames = [
      'こにかん',
      'アソルト',
      'メンション',
      '真木瑠偉',
      '聡明',
      'ディスクライ',
      'メル里香',
      '西面',
      'ぎーる乱掘',
      'メメン',
    ];
    expect(ALL_CHARACTER_IDS).toHaveLength(10);
    const catalogNames = ALL_CHARACTER_IDS.map((id) => CHARACTER_CATALOG[id].nameJa);
    for (const name of requiredNames) {
      expect(catalogNames).toContain(name);
    }

    // Distinct Stand names for all 10 characters
    const standNames = new Set(ALL_CHARACTER_IDS.map((id) => CHARACTER_CATALOG[id].standNameJa));
    expect(standNames.size).toBe(10);

    // Every character gets an Eye-Catch cue
    const eyeCatchIds = new Set(EYECATCH_CUES.map((c) => c.characterId));
    for (const id of ALL_CHARACTER_IDS) {
      expect(eyeCatchIds.has(id)).toBe(true);
    }
  });

  it('manifests every character & Stand visibly and resolves Memen defeat in Act 5', () => {
    for (const id of ALL_CHARACTER_IDS) {
      const track = CHARACTER_TRACKS[id];
      expect(track.length).toBeGreaterThanOrEqual(8);

      let maxStandDeploy = 0;
      let everVisible = false;
      for (let t = 0; t <= STORY_DURATION; t += 1) {
        const st = evaluateCharacterTrack(track, t);
        expect(Number.isFinite(st.x)).toBe(true);
        expect(Number.isFinite(st.y)).toBe(true);
        expect(Number.isFinite(st.z)).toBe(true);
        expect(Number.isFinite(st.rotY)).toBe(true);
        if (st.visible) everVisible = true;
        if (st.standDeploy > maxStandDeploy) maxStandDeploy = st.standDeploy;
      }
      expect(everVisible).toBe(true);
      expect(maxStandDeploy).toBeGreaterThanOrEqual(0.95);
    }

    // Memen is defeated before dawn epilogue
    const memenLate = evaluateCharacterTrack(CHARACTER_TRACKS.memen, 343);
    expect(memenLate.action).toBe('defeated');

    // Protagonists & 3 allies celebrate at dawn finale
    for (const hero of ['assault', 'mention', 'nishimen', 'giiru', 'konikan'] as const) {
      const finale = evaluateCharacterTrack(CHARACTER_TRACKS[hero], 358);
      expect(finale.visible).toBe(true);
      expect(finale.action).toBe('victorySalute');
    }
  });

  it('covers [0, 360] with contiguous camera shots, VFX, subtitles, and valid grades', () => {
    expect(CAMERA_SHOTS[0]?.start).toBe(0);
    expect(CAMERA_SHOTS[CAMERA_SHOTS.length - 1]?.end).toBe(360);
    for (let i = 1; i < CAMERA_SHOTS.length; i++) {
      expect(CAMERA_SHOTS[i]!.start).toBe(CAMERA_SHOTS[i - 1]!.end);
    }
    expect(VFX_EVENTS.length).toBeGreaterThanOrEqual(30);
    expect(SUBTITLE_CUES.length).toBeGreaterThanOrEqual(35);

    for (let t = 0; t <= 360; t += 5) {
      const grade = evaluateVisualGrade(t);
      expect(Number.isFinite(grade.hueShift)).toBe(true);
      expect(Number.isFinite(grade.saturation)).toBe(true);
      expect(grade.radialBlur).toBeGreaterThanOrEqual(0);
    }
  });

  it('culls internal shared faces accurately in VoxelGrid mesher', () => {
    const g = new VoxelGrid();
    // Solid 2x2x2 cube = 8 voxels, 24 exterior faces = 48 triangles (not 96!)
    g.box(0, 0, 0, 1, 1, 1, 0xd4a24c, 'matte', 0);
    const built = g.buildMeshes(0.1);
    expect(built.voxelCount).toBe(8);
    expect(built.triangleCount).toBe(48);
  });
});
