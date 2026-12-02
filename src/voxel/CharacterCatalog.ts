import type { CharacterId, FactionId } from '../story/StoryTypes';

export type HairStyle =
  | 'spiky'
  | 'windswept'
  | 'maskTopknot'
  | 'gogglesWild'
  | 'brimmedHat'
  | 'longNoble'
  | 'slickGlasses'
  | 'hoodedVisor'
  | 'twinTails'
  | 'hornedCrown';

export type StandArchetype =
  | 'knightBrawler'
  | 'aeroResonance'
  | 'samuraiHorizon'
  | 'drillTitan'
  | 'chronoClockwork'
  | 'thornSpire'
  | 'prismGeometric'
  | 'opticStalker'
  | 'moltenSerenade'
  | 'apocalypseFourArm';

export interface CharacterPalette {
  skin: number;
  hair: number;
  eye: number;
  primary: number;
  secondary: number;
  accent: number;
  trim: number;
  standBody: number;
  standArmor: number;
  standGlow: number;
}

export interface CharacterSpec {
  id: CharacterId;
  nameJa: string;
  nameEn: string;
  faction: FactionId;
  factionLabel: string;
  roleTitle: string;
  heightScale: number;
  shoulderWidth: number;
  hairStyle: HairStyle;
  hasCape: boolean;
  hasScarf: boolean;
  standNameJa: string;
  standNameEn: string;
  standAbilityJa: string;
  standArchetype: StandArchetype;
  standScale: number;
  palette: CharacterPalette;
}

export const CHARACTER_CATALOG: Record<CharacterId, CharacterSpec> = {
  assault: {
    id: 'assault',
    nameJa: 'アソルト',
    nameEn: 'ASSAULT',
    faction: 'protagonist',
    factionLabel: 'PROTAGONIST · 超人闘士',
    roleTitle: '主人公・超高速体術使い',
    heightScale: 1.03,
    shoulderWidth: 1.05,
    hairStyle: 'spiky',
    hasCape: true,
    hasScarf: false,
    standNameJa: 'クリムゾン・オーバードライブ',
    standNameEn: 'CRIMSON OVERDRIVE',
    standAbilityJa: '衝撃の運動エネルギーを連鎖増幅する超音速連打スタンド',
    standArchetype: 'knightBrawler',
    standScale: 1.18,
    palette: {
      skin: 0xf1c7a4,
      hair: 0xe6edf5,
      eye: 0xffc83b,
      primary: 0x191a22,
      secondary: 0xb8231e,
      accent: 0xe2ae46,
      trim: 0xff4933,
      standBody: 0x8f1814,
      standArmor: 0xdfad4b,
      standGlow: 0xff5a2c,
    },
  },
  mention: {
    id: 'mention',
    nameJa: 'メンション',
    nameEn: 'MENTION',
    faction: 'protagonist',
    factionLabel: 'PROTAGONIST · 盟友',
    roleTitle: 'アソルトの親友・超反射体術使い',
    heightScale: 1.0,
    shoulderWidth: 0.98,
    hairStyle: 'windswept',
    hasCape: false,
    hasScarf: true,
    standNameJa: 'アジュール・リゾナンス',
    standNameEn: 'AZURE RESONANCE',
    standAbilityJa: '空間座標を共鳴リンクし瞬時転移と精密連撃を生む蒼銀スタンド',
    standArchetype: 'aeroResonance',
    standScale: 1.12,
    palette: {
      skin: 0xf2ccb0,
      hair: 0x203552,
      eye: 0x3ef0ff,
      primary: 0x152338,
      secondary: 0x246794,
      accent: 0x3adcf0,
      trim: 0xcbe9f7,
      standBody: 0x1a4e78,
      standArmor: 0xc6e2f5,
      standGlow: 0x32f0ff,
    },
  },
  nishimen: {
    id: 'nishimen',
    nameJa: '西面',
    nameEn: 'NISHIMEN',
    faction: 'ally',
    factionLabel: 'ALLY · 奥村の守護者',
    roleTitle: '古社を守る孤高の剣客',
    heightScale: 1.06,
    shoulderWidth: 1.04,
    hairStyle: 'maskTopknot',
    hasCape: true,
    hasScarf: false,
    standNameJa: 'ウエスト・ホライゾン',
    standNameEn: 'WEST HORIZON',
    standAbilityJa: 'あらゆる衝撃を西方位相へ偏向反射し空間断層を斬る武神スタンド',
    standArchetype: 'samuraiHorizon',
    standScale: 1.2,
    palette: {
      skin: 0xeac2a0,
      hair: 0xd9dde6,
      eye: 0xffb845,
      primary: 0x17322b,
      secondary: 0xe6e1d5,
      accent: 0x3dc99a,
      trim: 0xd4a94f,
      standBody: 0x1c5947,
      standArmor: 0xe2e4dc,
      standGlow: 0x4bffb8,
    },
  },
  giiru: {
    id: 'giiru',
    nameJa: 'ぎーる乱掘',
    nameEn: 'GIIRU RANKUTSU',
    faction: 'ally',
    factionLabel: 'ALLY · 破砕の豪傑',
    roleTitle: '大地を穿つ剛腕の採掘闘士',
    heightScale: 1.12,
    shoulderWidth: 1.24,
    hairStyle: 'gogglesWild',
    hasCape: false,
    hasScarf: false,
    standNameJa: 'ディープ・ドリラー・ギール',
    standNameEn: 'DEEP DRILLER GIIRU',
    standAbilityJa: '双腕の超回転ドリルで地殻と戦場地形を操る重機巨神スタンド',
    standArchetype: 'drillTitan',
    standScale: 1.32,
    palette: {
      skin: 0xdca57c,
      hair: 0x452b1c,
      eye: 0xffd04d,
      primary: 0x3b2c22,
      secondary: 0xd48a28,
      accent: 0xf4c344,
      trim: 0x8f562b,
      standBody: 0x2c2827,
      standArmor: 0xe09f2d,
      standGlow: 0xffaa22,
    },
  },
  konikan: {
    id: 'konikan',
    nameJa: 'こにかん',
    nameEn: 'KONIKAN',
    faction: 'ally',
    factionLabel: 'ALLY · 時空の秘術師',
    roleTitle: '戦局を覆す変幻自在の策士',
    heightScale: 0.96,
    shoulderWidth: 0.95,
    hairStyle: 'brimmedHat',
    hasCape: true,
    hasScarf: false,
    standNameJa: 'クロノ・コニカル',
    standNameEn: 'CHRONO CONICAL',
    standAbilityJa: '円錐領域内の時間流速を極限遅延させる真鍮歯車の秘術スタンド',
    standArchetype: 'chronoClockwork',
    standScale: 1.15,
    palette: {
      skin: 0xf0cbb2,
      hair: 0x2c2224,
      eye: 0x62ff9e,
      primary: 0x5c1922,
      secondary: 0x23202a,
      accent: 0xdba94c,
      trim: 0x4ef09c,
      standBody: 0x8c6d2f,
      standArmor: 0x293b35,
      standGlow: 0x52ffaa,
    },
  },
  makiRui: {
    id: 'makiRui',
    nameJa: '真木瑠偉',
    nameEn: 'MAKI RUI',
    faction: 'minion',
    factionLabel: 'MEMEN FOUR · 先鋒',
    roleTitle: 'メメン四天王・紅棘の斬込隊長',
    heightScale: 1.04,
    shoulderWidth: 1.02,
    hairStyle: 'longNoble',
    hasCape: true,
    hasScarf: false,
    standNameJa: 'スカーレット・スパイア',
    standNameEn: 'SCARLET SPIRE',
    standAbilityJa: '紅結晶の棘柱を無数に射出し戦場を貫く穿孔スタンド',
    standArchetype: 'thornSpire',
    standScale: 1.18,
    palette: {
      skin: 0xebd0c0,
      hair: 0x3b1222,
      eye: 0xff2e55,
      primary: 0x1b1118,
      secondary: 0x73142c,
      accent: 0xe6294b,
      trim: 0xc29861,
      standBody: 0x590d20,
      standArmor: 0x26141c,
      standGlow: 0xff2452,
    },
  },
  soumei: {
    id: 'soumei',
    nameJa: '聡明',
    nameEn: 'SOUMEI',
    faction: 'minion',
    factionLabel: 'MEMEN FOUR · 参謀',
    roleTitle: 'メメン四天王・冷徹なる光路計算者',
    heightScale: 1.05,
    shoulderWidth: 0.96,
    hairStyle: 'slickGlasses',
    hasCape: true,
    hasScarf: false,
    standNameJa: 'ロジック・プリズム',
    standNameEn: 'LOGIC PRISM',
    standAbilityJa: '光学プリズム格子を展開し多角屈折レーザーで敵を封殺するスタンド',
    standArchetype: 'prismGeometric',
    standScale: 1.16,
    palette: {
      skin: 0xf0d7c7,
      hair: 0x9fb5cc,
      eye: 0x7df5ff,
      primary: 0xdce2ea,
      secondary: 0x253242,
      accent: 0x4ecbff,
      trim: 0x9ab2cc,
      standBody: 0xc5d8eb,
      standArmor: 0x345270,
      standGlow: 0x6ce8ff,
    },
  },
  descry: {
    id: 'descry',
    nameJa: 'ディスクライ',
    nameEn: 'DESCRY',
    faction: 'minion',
    factionLabel: 'MEMEN FOUR · 隠密奇襲',
    roleTitle: 'メメン四天王・死角を狩る追跡者',
    heightScale: 1.01,
    shoulderWidth: 0.98,
    hairStyle: 'hoodedVisor',
    hasCape: true,
    hasScarf: false,
    standNameJa: 'ファントム・ディスクライ',
    standNameEn: 'PHANTOM DESCRY',
    standAbilityJa: '空間距離感と視覚を歪曲し死角から斬撃を叩き込む隠密スタンド',
    standArchetype: 'opticStalker',
    standScale: 1.16,
    palette: {
      skin: 0xd2bca8,
      hair: 0x1e2420,
      eye: 0x7eff3b,
      primary: 0x1d2320,
      secondary: 0x2f4235,
      accent: 0x78ff38,
      trim: 0x4f6152,
      standBody: 0x18261d,
      standArmor: 0x3b4d3f,
      standGlow: 0x80ff38,
    },
  },
  meruRika: {
    id: 'meruRika',
    nameJa: 'メル里香',
    nameEn: 'MERU RIKA',
    faction: 'minion',
    factionLabel: 'MEMEN FOUR · 殲滅',
    roleTitle: 'メメン四天王・灼熱融解の紅一点',
    heightScale: 0.94,
    shoulderWidth: 0.9,
    hairStyle: 'twinTails',
    hasCape: false,
    hasScarf: true,
    standNameJa: 'メルト・セレナーデ',
    standNameEn: 'MELT SERENADE',
    standAbilityJa: '触れた大地と物質を灼熱溶岩へ融解爆散させる高熱波動スタンド',
    standArchetype: 'moltenSerenade',
    standScale: 1.14,
    palette: {
      skin: 0xf7d8c8,
      hair: 0xf29eb4,
      eye: 0xff6e2e,
      primary: 0x21151b,
      secondary: 0xc9556c,
      accent: 0xff8b42,
      trim: 0xf0c286,
      standBody: 0x5c1b29,
      standArmor: 0xe6a17c,
      standGlow: 0xff6b24,
    },
  },
  memen: {
    id: 'memen',
    nameJa: 'メメン',
    nameEn: 'MEMEN',
    faction: 'boss',
    factionLabel: 'FINAL BOSS · 世界が恐れる破壊の化身',
    roleTitle: '最強のボス・終末破壊の支配者',
    heightScale: 1.24,
    shoulderWidth: 1.28,
    hairStyle: 'hornedCrown',
    hasCape: true,
    hasScarf: false,
    standNameJa: 'アポカリプス・メメント',
    standNameEn: 'APOCALYPSE MEMENTO',
    standAbilityJa: '大地・空間・物質をボクセル単位で崩壊消滅させる世界最恐の四腕破壊スタンド',
    standArchetype: 'apocalypseFourArm',
    standScale: 1.62,
    palette: {
      skin: 0xc9bec0,
      hair: 0x161218,
      eye: 0xff3018,
      primary: 0x0d0b10,
      secondary: 0x3b0910,
      accent: 0xf0b53e,
      trim: 0xff3b1f,
      standBody: 0x100c12,
      standArmor: 0xc99636,
      standGlow: 0xff2b14,
    },
  },
};

export const ALL_CHARACTER_IDS: readonly CharacterId[] = [
  'assault',
  'mention',
  'nishimen',
  'giiru',
  'konikan',
  'makiRui',
  'soumei',
  'descry',
  'meruRika',
  'memen',
] as const;
