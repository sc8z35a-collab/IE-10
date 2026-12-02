export type CharacterId =
  | 'assault'
  | 'mention'
  | 'nishimen'
  | 'giiru'
  | 'konikan'
  | 'makiRui'
  | 'soumei'
  | 'descry'
  | 'meruRika'
  | 'memen';

export type FactionId = 'protagonist' | 'ally' | 'minion' | 'boss';

export type CharacterPoseAction =
  | 'idle'
  | 'walk'
  | 'sprint'
  | 'leap'
  | 'backflip'
  | 'wallKick'
  | 'martialCombo'
  | 'guard'
  | 'stagger'
  | 'kneel'
  | 'jojoPose'
  | 'standCommand'
  | 'barrageSync'
  | 'ultimateBurst'
  | 'floatMenacing'
  | 'defeated'
  | 'victorySalute';

export type StandPoseAction =
  | 'hidden'
  | 'summon'
  | 'hoverGuard'
  | 'barrage'
  | 'heavyStrike'
  | 'beamCast'
  | 'domainPulse'
  | 'drillSurge'
  | 'timeCone'
  | 'cataclysm'
  | 'awakenedStrike'
  | 'shatter';

export interface Vec3Tuple {
  x: number;
  y: number;
  z: number;
}

export interface CharacterKeyframe {
  t: number;
  x: number;
  y: number;
  z: number;
  rotY: number;
  visible: boolean;
  action: CharacterPoseAction;
  standAction: StandPoseAction;
  standDeploy: number; // 0 = hidden, 1 = fully manifested
  auraIntensity: number; // 0..2
  awakened?: number; // 0..1
  afterimage?: number; // 0..1
}

export interface CameraShot {
  id: string;
  start: number;
  end: number;
  posStart: [number, number, number];
  posEnd: [number, number, number];
  lookStart: [number, number, number];
  lookEnd: [number, number, number];
  fovStart?: number;
  fovEnd?: number;
  rollStart?: number;
  rollEnd?: number;
  dofFocus?: number;
  dofBokeh?: number;
  shake?: number;
  ease?: 'linear' | 'smooth' | 'easeOut' | 'easeInOut';
}

export interface SubtitleCue {
  start: number;
  end: number;
  speaker: string;
  text: string;
}

export interface EyeCatchCue {
  start: number;
  end: number;
  characterId: CharacterId;
}

export interface ActDefinition {
  index: number;
  code: string;
  title: string;
  subtitle: string;
  start: number;
  end: number;
}

export type VfxEventType =
  | 'shockwave'
  | 'standAuraBurst'
  | 'crimsonSpikes'
  | 'prismLasers'
  | 'phantomSlash'
  | 'meltEruption'
  | 'westBarrier'
  | 'drillQuake'
  | 'chronoCone'
  | 'memenCataclysm'
  | 'skyRift'
  | 'awakeningBeam'
  | 'terrainShatter'
  | 'onomatopoeia'
  | 'hitSparks'
  | 'barrageClash';

export interface VfxEvent {
  id: string;
  t: number;
  duration: number;
  type: VfxEventType;
  origin: [number, number, number];
  target?: [number, number, number];
  color: number;
  secondaryColor?: number;
  scale?: number;
  label?: string; // e.g., 'ゴゴゴ', 'ドドド', 'オラァ', 'バァーン'
}

export interface VisualGradeCue {
  start: number;
  end: number;
  hueShift?: number; // radians for dramatic JoJo palette shift
  saturation?: number; // 1.0 default
  radialBlur?: number; // 0..1
  chromatic?: number; // 0..1
  speedlines?: number; // 0..1
  flash?: number; // 0..1
  timeScale?: number; // 0.25 bullet time .. 1.0 normal
  shockScreen?: {
    x: number;
    y: number;
    strength: number;
  };
}

export interface EnvironmentState {
  phase: 'dusk' | 'storm' | 'apocalypse' | 'dawn';
  skyTop: number;
  skyHorizon: number;
  fogColor: number;
  fogDensity: number;
  sunColor: number;
  sunIntensity: number;
  sunDir: [number, number, number];
  ambientColor: number;
  ambientIntensity: number;
  destructionLevel: number; // 0..1
  skyRiftIntensity: number; // 0..1
  lightningFlash: number; // 0..1
  godRayIntensity: number; // 0..1
}
