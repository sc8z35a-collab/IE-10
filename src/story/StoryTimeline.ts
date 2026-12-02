import type {
  ActDefinition,
  CameraShot,
  CharacterId,
  CharacterKeyframe,
  EyeCatchCue,
  SubtitleCue,
  VfxEvent,
  VisualGradeCue,
} from './StoryTypes';

export const STORY_DURATION = 360; // Exact 6 minutes (360.0 seconds)

export const STORY_ACTS: readonly ActDefinition[] = [
  {
    index: 0,
    code: 'ACT I',
    title: '第一幕：村奥の異変と超人の疾走',
    subtitle: 'アソルト＆メンション、古社の異変へ踏み込む',
    start: 0,
    end: 60,
  },
  {
    index: 1,
    code: 'ACT II',
    title: '第二幕：四天王襲撃・絶体絶命の包囲網',
    subtitle: '真木瑠偉・聡明・ディスクライ・メル里香の猛攻',
    start: 60,
    end: 130,
  },
  {
    index: 2,
    code: 'ACT III',
    title: '第三幕：奥村の三傑参戦と逆転共闘',
    subtitle: '西面・ぎーる乱掘・こにかん、戦場へ集結す',
    start: 130,
    end: 210,
  },
  {
    index: 3,
    code: 'ACT IV',
    title: '第四幕：終末降臨・破壊の化身メメン',
    subtitle: '世界が恐れる最恐スタンド『アポカリプス・メメント』',
    start: 210,
    end: 310,
  },
  {
    index: 4,
    code: 'ACT V',
    title: '第五幕：最終覚醒・メメン撃破と夜明け',
    subtitle: '十のスタンドが刻んだ村奥の審判',
    start: 310,
    end: 360,
  },
] as const;

export const EYECATCH_CUES: readonly EyeCatchCue[] = [
  { start: 34, end: 40, characterId: 'assault' },
  { start: 41, end: 47, characterId: 'mention' },
  { start: 62, end: 68, characterId: 'makiRui' },
  { start: 78, end: 84, characterId: 'soumei' },
  { start: 93, end: 99, characterId: 'descry' },
  { start: 102, end: 108, characterId: 'meruRika' },
  { start: 132, end: 138, characterId: 'nishimen' },
  { start: 150, end: 156, characterId: 'giiru' },
  { start: 170, end: 176, characterId: 'konikan' },
  { start: 216, end: 224, characterId: 'memen' },
] as const;

export const SUBTITLE_CUES: readonly SubtitleCue[] = [
  // ACT I (0 - 60)
  { start: 3, end: 10, speaker: 'ナレーション', text: '山深い村の奥地——古社を囲む静寂の大気が、突如として異様な重圧に震え始めた。' },
  { start: 11, end: 17, speaker: 'ナレーション', text: '世界中の誰もがその名を口にすることすら恐れる最恐の破壊者「メメン」。その影が、この地へ迫っていた。' },
  { start: 19, end: 25, speaker: 'アソルト', text: 'メンション、感じるか！　この村の奥から凄まじいスタンド圧が渦巻いている！' },
  { start: 26, end: 33, speaker: 'メンション', text: 'ああ、並の気配じゃないなアソルト！　俺たちの身体能力とスタンドなら、正面から突破できる！' },
  { start: 34, end: 40, speaker: 'アソルト', text: '出ろ、『クリムゾン・オーバードライブ』！　どんな敵だろうと、俺の連打で吹き飛ばしてやる！' },
  { start: 41, end: 47, speaker: 'メンション', text: '空間座標ロック完了——『アジュール・リゾナンス』！　背中なら任せろ、アソルト！' },
  { start: 51, end: 59, speaker: '真木瑠偉', text: 'ほう……メメン様のお膝元へ自ら飛び込んでくるとは愚かな。ここで消えてもらうぞ！' },

  // ACT II (60 - 130)
  { start: 62, end: 69, speaker: '真木瑠偉', text: '貫け、『スカーレット・スパイア』！　紅の結晶棘で貴様らの超人的な脚を縫い止める！' },
  { start: 70, end: 76, speaker: 'アソルト', text: '甘いな！　その程度の棘、跳躍とオーバードライブの連打で全部へし折ってやる！' },
  { start: 78, end: 85, speaker: '聡明', text: '計算通りだ。『ロジック・プリズム』展開——六角光路網の屈折レーザーから逃げ場はない。' },
  { start: 86, end: 92, speaker: 'メンション', text: '光路だろうが読んでみせる！　共鳴ステップで死角へ抜けるぞ！' },
  { start: 93, end: 100, speaker: 'ディスクライ', text: '視界を奪われた獲物は脆い……『ファントム・ディスクライ』、お前の距離感は既に狂っている！' },
  { start: 102, end: 109, speaker: 'メル里香', text: 'あははっ！　大地ごと溶かしてあげる！　燃え上がれ『メルト・セレナーデ』！！' },
  { start: 112, end: 120, speaker: 'アソルト', text: 'くそっ、四方向からの同時連携……！　メンション、無理をするな、俺の後ろに下がれ！' },
  { start: 121, end: 129, speaker: '聡明', text: 'チェックメイトだ。四天王全員のスタンド出力で、貴様ら二人を今ここで沈める。' },

  // ACT III (130 - 210)
  { start: 132, end: 139, speaker: '西面', text: '——我が古社の境内で好き勝手は許さん。『ウエスト・ホライゾン』、全衝撃を西方へ偏向せよ！' },
  { start: 140, end: 147, speaker: 'アソルト', text: '四人の一撃を一瞬で弾き返しただと！？　あんたは……この村の守護者か！' },
  { start: 150, end: 157, speaker: 'ぎーる乱掘', text: 'ガハハハ！　俺を忘れちゃ困るぜ！　『ディープ・ドリラー・ギール』、大地ごとぶち抜くぞぉ！！' },
  { start: 158, end: 165, speaker: 'メル里香', text: 'きゃっ！？　溶岩の波が岩柱で全部押し返された！？　何なのこの馬鹿力！' },
  { start: 170, end: 178, speaker: 'こにかん', text: 'ふふ、役者は揃ったね。『クロノ・コニカル』——円錐領域の時間よ、しばし眠れ。' },
  { start: 179, end: 185, speaker: '聡明', text: 'なっ……プリズムレーザーの速度が極端に鈍化している！？　時間操作系のスタンドだと！？' },
  { start: 187, end: 196, speaker: '西面', text: 'アソルト、メンション！　こにかんの遅延領域が効いている今こそ好機だ、一斉に叩くぞ！' },
  { start: 197, end: 208, speaker: 'アソルト＆メンション', text: 'ああ！　最高の仲間が揃ったな！　『オーバードライブ』×『リゾナンス』——全速連撃、オラァァァ！！' },

  // ACT IV (210 - 310)
  { start: 211, end: 217, speaker: 'こにかん', text: '待って……空が裂けた！？　この圧倒的な破壊波動……まさか、本人が直々に……！' },
  { start: 218, end: 227, speaker: 'メメン', text: '余興は終わりだ。愚かな虫けらどもめ……世界が震える真の破壊を、その骨髄へ刻んでやろう。' },
  { start: 229, end: 238, speaker: 'メメン', text: '顕現せよ、我が終末の王——『アポカリプス・メメント』！！　大地も法則も、すべて塵へ還れ！' },
  { start: 240, end: 249, speaker: 'ぎーる乱掘', text: 'うおおおっ！？　地面が丸ごと剥がれて空へ浮き上がってる！　なんだこの規格外の破壊力は！！' },
  { start: 253, end: 262, speaker: 'アソルト', text: '怯むな！　俺たち五人のスタンドを繋げば、絶対に奴の懐へ届く！　西面、ぎーる、こにかん、頼む！' },
  { start: 264, end: 274, speaker: '西面＆ぎーる乱掘', text: '応！　『ウエスト・ホライゾン』最大展開！　『ディープ・ドリラー』突貫突破ぁっ！' },
  { start: 276, end: 284, speaker: 'こにかん', text: '『クロノ・コニカル』限界開放！　ほんの数秒でもメメンの破壊波動を遅らせてみせる！' },
  { start: 286, end: 296, speaker: 'メメン', text: '無駄だと言ったはずだ！　時間遅延ごと空間を粉砕する——終末崩壊『カタクリズム・デストラクション』！！' },
  { start: 299, end: 308, speaker: 'メンション', text: 'ぐっ……三人が吹き飛ばされた……！　アソルト、まだ立てるか……奴の最後の一撃が来るぞ……！' },

  // ACT V (310 - 360)
  { start: 311, end: 319, speaker: 'アソルト', text: '立てるに決まってる……！　仲間が命を張って繋いだこの一秒、無駄になんかさせるか！' },
  { start: 320, end: 326, speaker: 'メンション', text: '身体能力もスタンドも、限界の先へ共鳴させる！　行くぞアソルト——最終覚醒だ！！' },
  { start: 327, end: 335, speaker: 'アソルト＆メンション', text: '『クリムゾン・オーバードライブ』×『アジュール・リゾナンス』極限連動——メメン、お前の破壊を打ち砕く！！' },
  { start: 336, end: 343, speaker: 'メメン', text: '馬鹿な……我が『アポカリプス・メメント』の破壊波動が押し返されるだと！？　ぐあああああっ！！' },
  { start: 345, end: 352, speaker: 'ナレーション', text: '空の亀裂が閉じ、崩れかけた村の奥地へ穏やかな朝焼けの光が差し込んだ。' },
  { start: 353, end: 359.5, speaker: 'アソルト', text: '終わったな……メンション、西面、ぎーる乱掘、こにかん。お前たちとなら、どんな未来も切り拓ける。' },
] as const;

export const CHARACTER_TRACKS: Record<CharacterId, readonly CharacterKeyframe[]> = {
  // 1. ASSAULT (Protagonist — extraordinary physical agility + Crimson Overdrive)
  assault: [
    { t: 0, x: -2.2, y: 0, z: 18, rotY: Math.PI, visible: true, action: 'walk', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 14, x: -2.0, y: 0, z: 9.5, rotY: Math.PI, visible: true, action: 'sprint', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.2, afterimage: 0.7 },
    { t: 20, x: -4.2, y: 0, z: 3.5, rotY: Math.PI * 0.8, visible: true, action: 'leap', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.4, afterimage: 1.0 },
    { t: 24, x: -1.5, y: 0, z: 1.2, rotY: Math.PI * 0.5, visible: true, action: 'martialCombo', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.5, afterimage: 0.85 },
    { t: 30, x: -1.8, y: 0, z: 2.0, rotY: Math.PI, visible: true, action: 'backflip', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.6, afterimage: 0.9 },
    { t: 33.5, x: -1.8, y: 0, z: 4.0, rotY: Math.PI, visible: true, action: 'jojoPose', standAction: 'summon', standDeploy: 1, auraIntensity: 1.25 },
    { t: 41, x: -1.8, y: 0, z: 4.0, rotY: Math.PI, visible: true, action: 'standCommand', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 0.9 },
    { t: 54, x: -2.4, y: 0, z: 4.5, rotY: Math.PI, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.0 },
    // Act II: vs Maki Rui & Four Lieutenants
    { t: 62, x: -2.6, y: 0, z: 4.5, rotY: Math.PI * 0.92, visible: true, action: 'leap', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.1, afterimage: 0.9 },
    { t: 68, x: -4.5, y: 0, z: -1.5, rotY: Math.PI * 0.75, visible: true, action: 'barrageSync', standAction: 'barrage', standDeploy: 1, auraIntensity: 1.45 },
    { t: 76, x: -3.2, y: 0, z: 0.5, rotY: Math.PI * 1.1, visible: true, action: 'backflip', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.0, afterimage: 0.85 },
    { t: 88, x: -2.5, y: 0, z: 2.2, rotY: Math.PI * 0.85, visible: true, action: 'martialCombo', standAction: 'heavyStrike', standDeploy: 1, auraIntensity: 1.2 },
    { t: 102, x: -1.2, y: 0, z: 3.0, rotY: Math.PI, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.9, auraIntensity: 0.8 },
    { t: 112, x: -1.0, y: 0, z: 3.8, rotY: Math.PI, visible: true, action: 'kneel', standAction: 'hoverGuard', standDeploy: 0.75, auraIntensity: 0.7 },
    { t: 129, x: -1.0, y: 0, z: 3.8, rotY: Math.PI, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 0.85, auraIntensity: 0.9 },
    // Act III: Allies join & Counterattack!
    { t: 138, x: -2.0, y: 0, z: 3.5, rotY: Math.PI, visible: true, action: 'standCommand', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.05 },
    { t: 165, x: -3.2, y: 0, z: 2.0, rotY: Math.PI * 0.88, visible: true, action: 'sprint', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.2, afterimage: 0.75 },
    { t: 184, x: -4.2, y: 0, z: -2.2, rotY: Math.PI * 0.72, visible: true, action: 'wallKick', standAction: 'heavyStrike', standDeploy: 1, auraIntensity: 1.45, afterimage: 1.0 },
    { t: 194, x: -4.8, y: 0, z: -3.5, rotY: Math.PI * 0.8, visible: true, action: 'barrageSync', standAction: 'barrage', standDeploy: 1, auraIntensity: 1.65 },
    { t: 206, x: -2.0, y: 0, z: 2.5, rotY: Math.PI, visible: true, action: 'jojoPose', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.2 },
    // Act IV: Memen arrives & Cataclysm Battle
    { t: 222, x: -2.0, y: 0, z: 4.5, rotY: Math.PI, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.25 },
    { t: 238, x: -2.5, y: 0, z: 6.5, rotY: Math.PI, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.1 },
    { t: 254, x: -2.2, y: 0, z: 5.5, rotY: Math.PI, visible: true, action: 'sprint', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.4, afterimage: 0.9 },
    { t: 266, x: -1.8, y: 0, z: -0.5, rotY: Math.PI, visible: true, action: 'wallKick', standAction: 'barrage', standDeploy: 1, auraIntensity: 1.65, afterimage: 1.0 },
    { t: 278, x: -1.4, y: 0, z: -2.2, rotY: Math.PI, visible: true, action: 'barrageSync', standAction: 'barrage', standDeploy: 1, auraIntensity: 1.75 },
    { t: 290, x: -3.0, y: 0, z: 6.2, rotY: Math.PI, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.7, auraIntensity: 0.8 },
    { t: 300, x: -2.2, y: 0, z: 7.4, rotY: Math.PI, visible: true, action: 'kneel', standAction: 'hoverGuard', standDeploy: 0.6, auraIntensity: 0.7 },
    // Act V: Ultimate Awakening & Victory!
    { t: 311, x: -1.6, y: 0, z: 6.8, rotY: Math.PI, visible: true, action: 'ultimateBurst', standAction: 'summon', standDeploy: 1, auraIntensity: 2.0, awakened: 0.85 },
    { t: 321, x: -1.5, y: 0, z: 4.2, rotY: Math.PI, visible: true, action: 'leap', standAction: 'awakenedStrike', standDeploy: 1, auraIntensity: 2.0, awakened: 1.0, afterimage: 1.0 },
    { t: 329, x: -1.1, y: 0, z: -2.2, rotY: Math.PI, visible: true, action: 'barrageSync', standAction: 'awakenedStrike', standDeploy: 1, auraIntensity: 2.0, awakened: 1.0, afterimage: 1.0 },
    { t: 342, x: -1.4, y: 0, z: 1.5, rotY: Math.PI, visible: true, action: 'jojoPose', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.1, awakened: 0.6 },
    { t: 351, x: -1.2, y: 0, z: 2.0, rotY: 0, visible: true, action: 'victorySalute', standAction: 'hoverGuard', standDeploy: 0.7, auraIntensity: 0.45, awakened: 0.2 },
    { t: 360, x: -1.2, y: 0, z: 2.0, rotY: 0, visible: true, action: 'victorySalute', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.15, awakened: 0 },
  ],

  // 2. MENTION (Best friend — extraordinary agility + Azure Resonance)
  mention: [
    { t: 0, x: 2.2, y: 0, z: 18, rotY: Math.PI, visible: true, action: 'walk', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 14, x: 2.1, y: 0, z: 9.5, rotY: Math.PI, visible: true, action: 'sprint', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.2, afterimage: 0.7 },
    { t: 20, x: 4.4, y: 0, z: 3.8, rotY: -Math.PI * 0.8, visible: true, action: 'backflip', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.4, afterimage: 1.0 },
    { t: 24, x: 1.6, y: 0, z: 1.4, rotY: -Math.PI * 0.5, visible: true, action: 'martialCombo', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.5, afterimage: 0.85 },
    { t: 30, x: 2.0, y: 0, z: 2.2, rotY: Math.PI, visible: true, action: 'leap', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.6, afterimage: 0.9 },
    { t: 38, x: 1.8, y: 0, z: 4.0, rotY: Math.PI, visible: true, action: 'idle', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.5 },
    { t: 41, x: 1.8, y: 0, z: 4.0, rotY: Math.PI, visible: true, action: 'jojoPose', standAction: 'summon', standDeploy: 1, auraIntensity: 1.25 },
    { t: 54, x: 2.4, y: 0, z: 4.5, rotY: Math.PI, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.0 },
    // Act II: vs Soumei & Descry
    { t: 66, x: 3.4, y: 0, z: 2.2, rotY: Math.PI * 1.15, visible: true, action: 'sprint', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.1, afterimage: 0.85 },
    { t: 78, x: 4.8, y: 0, z: -0.6, rotY: Math.PI * 1.1, visible: true, action: 'backflip', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.25, afterimage: 1.0 },
    { t: 86, x: 3.6, y: 0, z: -2.0, rotY: Math.PI * 1.25, visible: true, action: 'barrageSync', standAction: 'barrage', standDeploy: 1, auraIntensity: 1.4 },
    { t: 96, x: 2.2, y: 0, z: 1.2, rotY: Math.PI * 0.85, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.9, auraIntensity: 0.9 },
    { t: 112, x: 1.2, y: 0, z: 3.8, rotY: Math.PI, visible: true, action: 'kneel', standAction: 'hoverGuard', standDeploy: 0.75, auraIntensity: 0.7 },
    { t: 129, x: 1.2, y: 0, z: 3.8, rotY: Math.PI, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 0.85, auraIntensity: 0.9 },
    // Act III: Counterattack with allies
    { t: 142, x: 2.4, y: 0, z: 3.2, rotY: Math.PI, visible: true, action: 'standCommand', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.1 },
    { t: 174, x: 3.8, y: 0, z: 0.5, rotY: Math.PI * 1.1, visible: true, action: 'leap', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.35, afterimage: 1.0 },
    { t: 192, x: 4.4, y: 0, z: -3.2, rotY: Math.PI * 1.2, visible: true, action: 'barrageSync', standAction: 'barrage', standDeploy: 1, auraIntensity: 1.6 },
    { t: 206, x: 2.0, y: 0, z: 2.5, rotY: Math.PI, visible: true, action: 'jojoPose', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.2 },
    // Act IV: Memen Battle
    { t: 222, x: 2.0, y: 0, z: 4.5, rotY: Math.PI, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.25 },
    { t: 238, x: 2.8, y: 0, z: 6.5, rotY: Math.PI, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.1 },
    { t: 254, x: 2.4, y: 0, z: 5.2, rotY: Math.PI, visible: true, action: 'sprint', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.4, afterimage: 0.9 },
    { t: 268, x: 2.2, y: 0, z: -0.8, rotY: Math.PI, visible: true, action: 'backflip', standAction: 'barrage', standDeploy: 1, auraIntensity: 1.6, afterimage: 1.0 },
    { t: 279, x: 1.5, y: 0, z: -2.2, rotY: Math.PI, visible: true, action: 'barrageSync', standAction: 'barrage', standDeploy: 1, auraIntensity: 1.75 },
    { t: 290, x: 3.2, y: 0, z: 6.2, rotY: Math.PI, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.7, auraIntensity: 0.8 },
    { t: 300, x: 2.2, y: 0, z: 7.4, rotY: Math.PI, visible: true, action: 'kneel', standAction: 'hoverGuard', standDeploy: 0.6, auraIntensity: 0.7 },
    // Act V: Ultimate Awakening & Victory!
    { t: 311, x: 1.6, y: 0, z: 6.8, rotY: Math.PI, visible: true, action: 'ultimateBurst', standAction: 'summon', standDeploy: 1, auraIntensity: 2.0, awakened: 0.85 },
    { t: 321, x: 1.5, y: 0, z: 4.2, rotY: Math.PI, visible: true, action: 'wallKick', standAction: 'awakenedStrike', standDeploy: 1, auraIntensity: 2.0, awakened: 1.0, afterimage: 1.0 },
    { t: 329, x: 1.1, y: 0, z: -2.2, rotY: Math.PI, visible: true, action: 'barrageSync', standAction: 'awakenedStrike', standDeploy: 1, auraIntensity: 2.0, awakened: 1.0, afterimage: 1.0 },
    { t: 342, x: 1.4, y: 0, z: 1.5, rotY: Math.PI, visible: true, action: 'jojoPose', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.1, awakened: 0.6 },
    { t: 351, x: 1.2, y: 0, z: 2.0, rotY: 0, visible: true, action: 'victorySalute', standAction: 'hoverGuard', standDeploy: 0.7, auraIntensity: 0.45, awakened: 0.2 },
    { t: 360, x: 1.2, y: 0, z: 2.0, rotY: 0, visible: true, action: 'victorySalute', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.15, awakened: 0 },
  ],

  // 3. NISHIMEN (Powerful Ally #1 — Village Guardian, West Horizon)
  nishimen: [
    { t: 0, x: -9, y: 0, z: -12, rotY: 0, visible: false, action: 'idle', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 129, x: -8, y: 0, z: -10, rotY: 0.4, visible: false, action: 'leap', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 130.5, x: -0.2, y: 0, z: 1.6, rotY: Math.PI, visible: true, action: 'jojoPose', standAction: 'domainPulse', standDeploy: 1, auraIntensity: 1.5 },
    { t: 141, x: -2.6, y: 0, z: 0.8, rotY: Math.PI * 0.9, visible: true, action: 'standCommand', standAction: 'heavyStrike', standDeploy: 1, auraIntensity: 1.3 },
    { t: 162, x: -5.2, y: 0, z: -1.2, rotY: Math.PI * 0.78, visible: true, action: 'sprint', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.2 },
    { t: 186, x: -6.2, y: 0, z: -3.6, rotY: Math.PI * 0.65, visible: true, action: 'barrageSync', standAction: 'heavyStrike', standDeploy: 1, auraIntensity: 1.55 },
    { t: 206, x: -5.2, y: 0, z: 3.2, rotY: Math.PI, visible: true, action: 'idle', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 0.9 },
    // Act IV vs Memen
    { t: 224, x: -5.0, y: 0, z: 4.8, rotY: Math.PI * 0.95, visible: true, action: 'guard', standAction: 'domainPulse', standDeploy: 1, auraIntensity: 1.4 },
    { t: 262, x: -4.2, y: 0, z: 0.6, rotY: Math.PI * 0.92, visible: true, action: 'standCommand', standAction: 'domainPulse', standDeploy: 1, auraIntensity: 1.6 },
    { t: 288, x: -6.8, y: 0, z: 5.5, rotY: Math.PI, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.5, auraIntensity: 0.7 },
    { t: 298, x: -6.8, y: 0, z: 6.4, rotY: Math.PI, visible: true, action: 'kneel', standAction: 'hidden', standDeploy: 0.2, auraIntensity: 0.4 },
    // Act V support & Dawn Victory
    { t: 316, x: -5.4, y: 0, z: 5.2, rotY: Math.PI * 0.9, visible: true, action: 'standCommand', standAction: 'domainPulse', standDeploy: 1, auraIntensity: 1.3 },
    { t: 344, x: -4.4, y: 0, z: 2.8, rotY: 0.2, visible: true, action: 'idle', standAction: 'hoverGuard', standDeploy: 0.6, auraIntensity: 0.4 },
    { t: 351, x: -4.4, y: 0, z: 2.8, rotY: 0.1, visible: true, action: 'victorySalute', standAction: 'hoverGuard', standDeploy: 0.5, auraIntensity: 0.3 },
    { t: 360, x: -4.4, y: 0, z: 2.8, rotY: 0.1, visible: true, action: 'victorySalute', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.1 },
  ],

  // 4. GIIRU RANKUTSU (Powerful Ally #2 — Deep Driller Giiru)
  giiru: [
    { t: 0, x: 10, y: 0, z: 12, rotY: -Math.PI * 0.75, visible: false, action: 'idle', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 147, x: 9, y: 0, z: 9, rotY: -Math.PI * 0.8, visible: false, action: 'leap', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 149, x: 4.8, y: 0, z: 2.5, rotY: Math.PI * 1.1, visible: true, action: 'jojoPose', standAction: 'drillSurge', standDeploy: 1, auraIntensity: 1.55 },
    { t: 158, x: 5.6, y: 0, z: -1.8, rotY: Math.PI * 1.15, visible: true, action: 'barrageSync', standAction: 'drillSurge', standDeploy: 1, auraIntensity: 1.5 },
    { t: 186, x: 6.2, y: 0, z: -4.0, rotY: Math.PI * 1.25, visible: true, action: 'ultimateBurst', standAction: 'drillSurge', standDeploy: 1, auraIntensity: 1.65 },
    { t: 206, x: 5.2, y: 0, z: 3.2, rotY: Math.PI, visible: true, action: 'idle', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 0.9 },
    // Act IV vs Memen
    { t: 224, x: 5.0, y: 0, z: 4.8, rotY: Math.PI * 1.05, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.35 },
    { t: 263, x: 4.4, y: 0, z: -0.2, rotY: Math.PI * 1.1, visible: true, action: 'sprint', standAction: 'drillSurge', standDeploy: 1, auraIntensity: 1.65 },
    { t: 288, x: 6.8, y: 0, z: 5.8, rotY: Math.PI, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.5, auraIntensity: 0.7 },
    { t: 298, x: 6.8, y: 0, z: 6.8, rotY: Math.PI, visible: true, action: 'kneel', standAction: 'hidden', standDeploy: 0.2, auraIntensity: 0.4 },
    // Act V support & Dawn Victory
    { t: 316, x: 5.4, y: 0, z: 5.2, rotY: Math.PI * 1.1, visible: true, action: 'standCommand', standAction: 'drillSurge', standDeploy: 1, auraIntensity: 1.3 },
    { t: 344, x: 4.4, y: 0, z: 2.8, rotY: -0.2, visible: true, action: 'idle', standAction: 'hoverGuard', standDeploy: 0.6, auraIntensity: 0.4 },
    { t: 351, x: 4.4, y: 0, z: 2.8, rotY: -0.1, visible: true, action: 'victorySalute', standAction: 'hoverGuard', standDeploy: 0.5, auraIntensity: 0.3 },
    { t: 360, x: 4.4, y: 0, z: 2.8, rotY: -0.1, visible: true, action: 'victorySalute', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.1 },
  ],

  // 5. KONIKAN (Powerful Ally #3 — Chrono Conical Time-Dilation Tactician)
  konikan: [
    { t: 0, x: 0, y: 0, z: -13, rotY: 0, visible: false, action: 'idle', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 167, x: -7, y: 0, z: 9, rotY: Math.PI * 0.8, visible: false, action: 'walk', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 169, x: 0.0, y: 0, z: 5.5, rotY: Math.PI, visible: true, action: 'jojoPose', standAction: 'timeCone', standDeploy: 1, auraIntensity: 1.55 },
    { t: 185, x: 0.0, y: 0, z: 3.5, rotY: Math.PI, visible: true, action: 'standCommand', standAction: 'timeCone', standDeploy: 1, auraIntensity: 1.4 },
    { t: 206, x: 0.0, y: 0, z: 4.8, rotY: Math.PI, visible: true, action: 'idle', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 0.9 },
    // Act IV vs Memen
    { t: 224, x: 0.0, y: 0, z: 6.8, rotY: Math.PI, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.3 },
    { t: 274, x: 0.0, y: 0, z: 3.6, rotY: Math.PI, visible: true, action: 'ultimateBurst', standAction: 'timeCone', standDeploy: 1, auraIntensity: 1.7 },
    { t: 289, x: 0.0, y: 0, z: 8.6, rotY: Math.PI, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.4, auraIntensity: 0.6 },
    { t: 299, x: 0.0, y: 0, z: 9.2, rotY: Math.PI, visible: true, action: 'kneel', standAction: 'hidden', standDeploy: 0.2, auraIntensity: 0.35 },
    // Act V support & Dawn Victory
    { t: 317, x: 0.0, y: 0, z: 7.8, rotY: Math.PI, visible: true, action: 'standCommand', standAction: 'timeCone', standDeploy: 1, auraIntensity: 1.35 },
    { t: 344, x: 0.0, y: 0, z: 4.2, rotY: 0, visible: true, action: 'idle', standAction: 'hoverGuard', standDeploy: 0.6, auraIntensity: 0.4 },
    { t: 351, x: 0.0, y: 0, z: 4.2, rotY: 0, visible: true, action: 'victorySalute', standAction: 'hoverGuard', standDeploy: 0.5, auraIntensity: 0.3 },
    { t: 360, x: 0.0, y: 0, z: 4.2, rotY: 0, visible: true, action: 'victorySalute', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.1 },
  ],

  // 6. MAKI RUI (Memen Four #1 — Scarlet Spire)
  makiRui: [
    { t: 0, x: -6.5, y: 0, z: -11, rotY: 0.2, visible: false, action: 'idle', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 49, x: -6.2, y: 0, z: -9.0, rotY: 0.25, visible: false, action: 'leap', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 51, x: -5.5, y: 0, z: -4.8, rotY: 0.25, visible: true, action: 'jojoPose', standAction: 'summon', standDeploy: 1, auraIntensity: 1.2 },
    { t: 62, x: -5.8, y: 0, z: -4.2, rotY: 0.22, visible: true, action: 'standCommand', standAction: 'beamCast', standDeploy: 1, auraIntensity: 1.5 },
    { t: 70, x: -5.4, y: 0, z: -3.2, rotY: 0.2, visible: true, action: 'barrageSync', standAction: 'barrage', standDeploy: 1, auraIntensity: 1.45 },
    { t: 112, x: -4.5, y: 0, z: -1.8, rotY: 0.35, visible: true, action: 'standCommand', standAction: 'beamCast', standDeploy: 1, auraIntensity: 1.4 },
    { t: 136, x: -6.4, y: 0, z: -4.6, rotY: 0.25, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.9, auraIntensity: 1.0 },
    { t: 186, x: -6.6, y: 0, z: -5.2, rotY: 0.25, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.1 },
    { t: 197, x: -8.6, y: 0, z: -7.5, rotY: 0.4, visible: true, action: 'stagger', standAction: 'shatter', standDeploy: 0.7, auraIntensity: 0.6 },
    { t: 204, x: -9.5, y: 0, z: -8.8, rotY: 0.4, visible: true, action: 'defeated', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 215, x: -9.5, y: 0, z: -8.8, rotY: 0.4, visible: false, action: 'defeated', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
  ],

  // 7. SOUMEI (Memen Four #2 — Logic Prism)
  soumei: [
    { t: 0, x: 2.5, y: 0, z: -11, rotY: -0.1, visible: false, action: 'idle', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 50, x: 2.4, y: 0, z: -9.2, rotY: -0.1, visible: false, action: 'walk', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 52, x: 2.2, y: 0, z: -5.6, rotY: -0.12, visible: true, action: 'idle', standAction: 'summon', standDeploy: 1, auraIntensity: 1.1 },
    { t: 78, x: 2.8, y: 0, z: -4.8, rotY: -0.18, visible: true, action: 'jojoPose', standAction: 'beamCast', standDeploy: 1, auraIntensity: 1.45 },
    { t: 112, x: 2.0, y: 0, z: -2.4, rotY: -0.2, visible: true, action: 'standCommand', standAction: 'beamCast', standDeploy: 1, auraIntensity: 1.4 },
    { t: 136, x: 2.8, y: 0, z: -5.4, rotY: -0.15, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.9, auraIntensity: 1.0 },
    { t: 175, x: 3.2, y: 0, z: -5.2, rotY: -0.15, visible: true, action: 'standCommand', standAction: 'beamCast', standDeploy: 1, auraIntensity: 1.2 },
    { t: 195, x: 5.4, y: 0, z: -7.8, rotY: -0.3, visible: true, action: 'stagger', standAction: 'shatter', standDeploy: 0.65, auraIntensity: 0.5 },
    { t: 204, x: 6.4, y: 0, z: -9.0, rotY: -0.3, visible: true, action: 'defeated', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 215, x: 6.4, y: 0, z: -9.0, rotY: -0.3, visible: false, action: 'defeated', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
  ],

  // 8. DESCRY (Memen Four #3 — Phantom Descry)
  descry: [
    { t: 0, x: -2.5, y: 0, z: -11, rotY: 0.1, visible: false, action: 'idle', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 50, x: -2.4, y: 0, z: -9.2, rotY: 0.1, visible: false, action: 'sprint', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 52, x: -2.2, y: 0, z: -5.8, rotY: 0.12, visible: true, action: 'idle', standAction: 'summon', standDeploy: 1, auraIntensity: 1.1 },
    { t: 93, x: 0.4, y: 0, z: -1.4, rotY: 0.1, visible: true, action: 'leap', standAction: 'heavyStrike', standDeploy: 1, auraIntensity: 1.5, afterimage: 0.85 },
    { t: 112, x: -1.8, y: 0, z: -2.2, rotY: 0.15, visible: true, action: 'standCommand', standAction: 'barrage', standDeploy: 1, auraIntensity: 1.4 },
    { t: 136, x: -3.2, y: 0, z: -5.4, rotY: 0.12, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.9, auraIntensity: 1.0 },
    { t: 186, x: -4.2, y: 0, z: -5.5, rotY: 0.15, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.1 },
    { t: 196, x: -5.8, y: 0, z: -8.2, rotY: 0.25, visible: true, action: 'stagger', standAction: 'shatter', standDeploy: 0.65, auraIntensity: 0.5 },
    { t: 204, x: -6.4, y: 0, z: -9.2, rotY: 0.25, visible: true, action: 'defeated', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 215, x: -6.4, y: 0, z: -9.2, rotY: 0.25, visible: false, action: 'defeated', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
  ],

  // 9. MERU RIKA (Memen Four #4 — Melt Serenade)
  meruRika: [
    { t: 0, x: 6.5, y: 0, z: -11, rotY: -0.25, visible: false, action: 'idle', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 50, x: 6.2, y: 0, z: -9.0, rotY: -0.25, visible: false, action: 'leap', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 52, x: 5.6, y: 0, z: -4.8, rotY: -0.25, visible: true, action: 'jojoPose', standAction: 'summon', standDeploy: 1, auraIntensity: 1.2 },
    { t: 102, x: 5.2, y: 0, z: -2.6, rotY: -0.35, visible: true, action: 'ultimateBurst', standAction: 'domainPulse', standDeploy: 1, auraIntensity: 1.55 },
    { t: 114, x: 4.4, y: 0, z: -1.6, rotY: -0.4, visible: true, action: 'standCommand', standAction: 'beamCast', standDeploy: 1, auraIntensity: 1.45 },
    { t: 154, x: 6.5, y: 0, z: -4.8, rotY: -0.28, visible: true, action: 'stagger', standAction: 'hoverGuard', standDeploy: 0.9, auraIntensity: 1.0 },
    { t: 186, x: 6.8, y: 0, z: -5.2, rotY: -0.25, visible: true, action: 'guard', standAction: 'hoverGuard', standDeploy: 1, auraIntensity: 1.1 },
    { t: 198, x: 8.6, y: 0, z: -7.6, rotY: -0.35, visible: true, action: 'stagger', standAction: 'shatter', standDeploy: 0.65, auraIntensity: 0.5 },
    { t: 204, x: 9.4, y: 0, z: -8.8, rotY: -0.35, visible: true, action: 'defeated', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 215, x: 9.4, y: 0, z: -8.8, rotY: -0.35, visible: false, action: 'defeated', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
  ],

  // 10. MEMEN (Final Boss — World-Feared Destroyer + Four-Armed Apocalypse Memento!)
  memen: [
    { t: 0, x: 0, y: 12, z: -6, rotY: 0, visible: false, action: 'floatMenacing', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 211, x: 0, y: 11.5, z: -6.2, rotY: 0, visible: false, action: 'floatMenacing', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
    { t: 213, x: 0, y: 7.5, z: -5.8, rotY: 0, visible: true, action: 'floatMenacing', standAction: 'hidden', standDeploy: 0, auraIntensity: 1.6 },
    { t: 222, x: 0, y: 2.2, z: -5.4, rotY: 0, visible: true, action: 'floatMenacing', standAction: 'summon', standDeploy: 0.9, auraIntensity: 1.9 },
    { t: 230, x: 0, y: 1.2, z: -5.2, rotY: 0, visible: true, action: 'jojoPose', standAction: 'cataclysm', standDeploy: 1.0, auraIntensity: 2.0 },
    { t: 252, x: 0, y: 0.8, z: -4.8, rotY: 0, visible: true, action: 'floatMenacing', standAction: 'hoverGuard', standDeploy: 1.0, auraIntensity: 1.8 },
    { t: 268, x: 0, y: 0.5, z: -4.4, rotY: 0, visible: true, action: 'barrageSync', standAction: 'barrage', standDeploy: 1.0, auraIntensity: 2.0 },
    { t: 284, x: 0, y: 1.6, z: -4.8, rotY: 0, visible: true, action: 'ultimateBurst', standAction: 'cataclysm', standDeploy: 1.0, auraIntensity: 2.0 },
    { t: 306, x: 0, y: 2.2, z: -5.0, rotY: 0, visible: true, action: 'floatMenacing', standAction: 'cataclysm', standDeploy: 1.0, auraIntensity: 2.0 },
    // Act V: Clashed & Defeated by Awakened Assault & Mention!
    { t: 326, x: 0, y: 1.0, z: -4.6, rotY: 0, visible: true, action: 'barrageSync', standAction: 'cataclysm', standDeploy: 1.0, auraIntensity: 2.0 },
    { t: 335, x: 0, y: 0.4, z: -5.6, rotY: 0, visible: true, action: 'stagger', standAction: 'shatter', standDeploy: 0.95, auraIntensity: 1.4 },
    { t: 342, x: 0, y: 0, z: -8.2, rotY: 0, visible: true, action: 'defeated', standAction: 'hidden', standDeploy: 0, auraIntensity: 0.2 },
    { t: 348, x: 0, y: 0, z: -8.2, rotY: 0, visible: false, action: 'defeated', standAction: 'hidden', standDeploy: 0, auraIntensity: 0 },
  ],
};

export const CAMERA_SHOTS: readonly CameraShot[] = [
  // ACT I: Village Outskirts Reveal & Superhuman Acrobatics (0 - 60)
  { id: 'act1_establish', start: 0, end: 14, posStart: [16, 11, 24], posEnd: [5, 4.5, 16], lookStart: [0, 3.5, -14], lookEnd: [0, 2.0, 4], fovStart: 54, fovEnd: 46 },
  { id: 'act1_sprint', start: 14, end: 24, posStart: [-9, 2.8, 12], posEnd: [8, 3.4, 7], lookStart: [0, 1.8, 7], lookEnd: [0, 2.2, 2], fovStart: 50, fovEnd: 54 },
  { id: 'act1_acrobat', start: 24, end: 33.5, posStart: [6, 2.2, 7], posEnd: [-6, 3.6, 8], lookStart: [0, 2.0, 1.5], lookEnd: [0, 2.0, 3.2], fovStart: 48, fovEnd: 44, shake: 0.04 },
  { id: 'act1_assault_reveal', start: 33.5, end: 41, posStart: [-4.5, 1.3, 8.2], posEnd: [-2.8, 2.4, 7.6], lookStart: [-1.8, 1.8, 4.0], lookEnd: [-1.8, 2.4, 3.8], fovStart: 36, fovEnd: 38, rollStart: -0.07, rollEnd: -0.02, dofFocus: 4.5, dofBokeh: 1.2 },
  { id: 'act1_mention_reveal', start: 41, end: 49, posStart: [4.6, 1.3, 8.2], posEnd: [2.8, 2.4, 7.6], lookStart: [1.8, 1.8, 4.0], lookEnd: [1.8, 2.4, 3.8], fovStart: 36, fovEnd: 38, rollStart: 0.07, rollEnd: 0.02, dofFocus: 4.5, dofBokeh: 1.2 },
  { id: 'act1_four_arrive', start: 49, end: 60, posStart: [0, 3.2, 11], posEnd: [9, 5.2, 6], lookStart: [0, 2.5, -6], lookEnd: [0, 2.0, -4.5], fovStart: 52, fovEnd: 46, shake: 0.08 },

  // ACT II: Four Lieutenants Assault (60 - 130)
  { id: 'act2_maki_spikes', start: 60, end: 76, posStart: [-10, 3.2, 4], posEnd: [-9, 2.4, -4], lookStart: [-5.2, 2.0, -3.5], lookEnd: [-4.5, 1.8, -1.8], fovStart: 46, fovEnd: 52, shake: 0.09 },
  { id: 'act2_soumei_prism', start: 76, end: 92, posStart: [10, 4.6, 4], posEnd: [8.5, 2.8, -4.5], lookStart: [3.2, 2.2, -3.2], lookEnd: [3.6, 2.0, -1.8], fovStart: 46, fovEnd: 50, shake: 0.06 },
  { id: 'act2_descry_meru', start: 92, end: 112, posStart: [-7, 4.4, 7.5], posEnd: [9.5, 4.8, 6.0], lookStart: [1.5, 1.8, -1.5], lookEnd: [1.2, 1.8, 1.5], fovStart: 52, fovEnd: 48, shake: 0.1 },
  { id: 'act2_cornered', start: 112, end: 130, posStart: [0, 6.2, 10.5], posEnd: [5.5, 2.2, 8.2], lookStart: [0, 1.5, 1.2], lookEnd: [0, 1.4, 3.5], fovStart: 48, fovEnd: 38, dofFocus: 5.5, dofBokeh: 0.9 },

  // ACT III: Three Powerful Allies Join & Counterattack (130 - 210)
  { id: 'act3_nishimen', start: 130, end: 148, posStart: [-5.5, 1.4, 7.5], posEnd: [4.2, 3.4, 6.8], lookStart: [-0.4, 2.0, 1.4], lookEnd: [-1.8, 2.0, -1.0], fovStart: 38, fovEnd: 48, rollStart: -0.06, rollEnd: 0, shake: 0.1 },
  { id: 'act3_giiru', start: 148, end: 168, posStart: [10.5, 1.8, 7.2], posEnd: [9.2, 4.2, -2.5], lookStart: [5.0, 2.2, 1.2], lookEnd: [5.6, 2.0, -2.0], fovStart: 40, fovEnd: 52, shake: 0.14 },
  { id: 'act3_konikan', start: 168, end: 186, posStart: [-4.5, 2.4, 11.2], posEnd: [6.8, 6.5, 8.2], lookStart: [0, 2.2, 3.5], lookEnd: [0, 2.5, -1.5], fovStart: 38, fovEnd: 54, dofFocus: 6.2, dofBokeh: 0.8 },
  { id: 'act3_team_crush', start: 186, end: 210, posStart: [-11, 5.5, 6], posEnd: [0, 4.2, 11.5], lookStart: [0, 2.0, -3.5], lookEnd: [0, 2.2, 2.5], fovStart: 54, fovEnd: 44, shake: 0.12 },

  // ACT IV: Final Boss Memen Descends & Apocalyptic Battle (210 - 310)
  { id: 'act4_sky_rift', start: 210, end: 224, posStart: [0, 2.2, 11.5], posEnd: [5.5, 2.4, 5.8], lookStart: [0, 14, -6], lookEnd: [0, 4.2, -5.4], fovStart: 58, fovEnd: 42, rollStart: 0.05, rollEnd: -0.04, shake: 0.1 },
  { id: 'act4_memen_stand', start: 224, end: 244, posStart: [8.2, 3.2, 5.2], posEnd: [-10.5, 6.4, 8.8], lookStart: [0, 3.6, -5.0], lookEnd: [0, 3.4, -4.8], fovStart: 48, fovEnd: 56, shake: 0.14 },
  { id: 'act4_heroes_charge', start: 244, end: 268, posStart: [-11, 4.5, 11], posEnd: [10.5, 3.8, 2.5], lookStart: [0, 2.2, 2.0], lookEnd: [0, 2.6, -2.5], fovStart: 52, fovEnd: 56, shake: 0.12 },
  { id: 'act4_clash_mid', start: 268, end: 286, posStart: [7.5, 2.6, 3.0], posEnd: [-7.5, 3.2, 1.8], lookStart: [0, 2.4, -3.0], lookEnd: [0, 2.6, -3.5], fovStart: 46, fovEnd: 52, shake: 0.14 },
  { id: 'act4_cataclysm', start: 286, end: 310, posStart: [-12, 8.5, 12], posEnd: [0, 2.2, 12.2], lookStart: [0, 2.8, -3.2], lookEnd: [0, 1.6, 5.5], fovStart: 58, fovEnd: 40, shake: 0.16, dofFocus: 5.8, dofBokeh: 0.8 },

  // ACT V: Final Awakening, Defeating Memen & Dawn Epilogue (310 - 360)
  { id: 'act5_awaken', start: 310, end: 322, posStart: [-4.8, 1.4, 10.6], posEnd: [4.8, 2.2, 10.0], lookStart: [0, 2.0, 6.2], lookEnd: [0, 2.2, 4.8], fovStart: 38, fovEnd: 46, rollStart: -0.06, rollEnd: 0.04, shake: 0.08 },
  { id: 'act5_final_rush', start: 322, end: 335, posStart: [10.8, 4.2, 4.5], posEnd: [9.5, 3.6, -3.2], lookStart: [0, 2.2, -1.8], lookEnd: [0, 2.6, -3.6], fovStart: 52, fovEnd: 48, shake: 0.14 },
  { id: 'act5_memen_fall', start: 335, end: 344, posStart: [-8.5, 5.2, 5.5], posEnd: [9.5, 6.2, 6.8], lookStart: [0, 2.8, -5.0], lookEnd: [0, 2.0, -4.5], fovStart: 48, fovEnd: 56, shake: 0.24 },
  { id: 'act5_dawn_finale', start: 344, end: 360, posStart: [0, 2.2, 9.8], posEnd: [0, 10.5, 20.5], lookStart: [0, 2.1, 2.0], lookEnd: [0, 3.8, -10], fovStart: 44, fovEnd: 52, ease: 'easeInOut' },
] as const;

export const VFX_EVENTS: readonly VfxEvent[] = [
  // Act I Stand Summons & JoJo Onomatopoeia
  { id: 'vfx_a1_assault_burst', t: 33.5, duration: 4.5, type: 'standAuraBurst', origin: [-1.8, 0, 4.0], color: 0xff492c, secondaryColor: 0xe6b44c, scale: 1.1 },
  { id: 'vfx_a1_sfx1', t: 34.0, duration: 5.5, type: 'onomatopoeia', origin: [-4.2, 2.8, 3.2], color: 0xff5a2c, scale: 1.0, label: 'ゴゴゴ' },
  { id: 'vfx_a1_mention_burst', t: 41.0, duration: 4.5, type: 'standAuraBurst', origin: [1.8, 0, 4.0], color: 0x32f0ff, secondaryColor: 0x8cc9ff, scale: 1.1 },
  { id: 'vfx_a1_sfx2', t: 41.5, duration: 5.0, type: 'onomatopoeia', origin: [4.2, 2.8, 3.2], color: 0x32f0ff, scale: 1.0, label: 'ドドド' },
  { id: 'vfx_a1_four_drop', t: 51.0, duration: 4.0, type: 'shockwave', origin: [0, 0.2, -5.2], color: 0xe6294b, secondaryColor: 0x3b1222, scale: 1.6 },

  // Act II Four Lieutenants Signatures
  { id: 'vfx_a2_spikes', t: 62.5, duration: 7.5, type: 'crimsonSpikes', origin: [-5.8, 0, -4.2], target: [-2.4, 0, 4.2], color: 0xff2452, scale: 1.2 },
  { id: 'vfx_a2_clash1', t: 69.0, duration: 6.0, type: 'barrageClash', origin: [-4.8, 0.4, -2.2], color: 0xff5a2c, secondaryColor: 0xff2452, scale: 1.25 },
  { id: 'vfx_a2_sfx_ora', t: 69.5, duration: 4.5, type: 'onomatopoeia', origin: [-6.5, 3.4, -2.5], color: 0xffc83b, scale: 1.1, label: 'オラァ!' },
  { id: 'vfx_a2_prism', t: 78.5, duration: 10.5, type: 'prismLasers', origin: [2.8, 0, -4.8], target: [4.2, 0, -0.4], color: 0x6ce8ff, secondaryColor: 0xffffff, scale: 1.0 },
  { id: 'vfx_a2_phantom', t: 93.5, duration: 5.5, type: 'phantomSlash', origin: [0.4, 0, -1.4], target: [2.4, 0, 1.8], color: 0x80ff38, scale: 1.2 },
  { id: 'vfx_a2_melt', t: 102.5, duration: 10.0, type: 'meltEruption', origin: [2.0, 0, 1.5], color: 0xff6b24, secondaryColor: 0xf29eb4, scale: 1.25 },
  { id: 'vfx_a2_converge', t: 118.0, duration: 11.0, type: 'prismLasers', origin: [0, 0, -3.0], target: [0, 0, 3.6], color: 0xff4252, secondaryColor: 0xff9a38, scale: 1.15 },

  // Act III Three Allies Rescue & Counterattack
  { id: 'vfx_a3_west_barrier', t: 130.5, duration: 8.5, type: 'westBarrier', origin: [0, 0, 2.2], color: 0x4bffb8, secondaryColor: 0xd4a94f, scale: 1.35 },
  { id: 'vfx_a3_sfx_west', t: 132.0, duration: 5.0, type: 'onomatopoeia', origin: [-3.6, 3.2, 1.6], color: 0x4bffb8, scale: 1.1, label: 'バァーン' },
  { id: 'vfx_a3_drill', t: 149.5, duration: 11.5, type: 'drillQuake', origin: [5.2, 0, -0.5], color: 0xffaa22, scale: 1.3 },
  { id: 'vfx_a3_sfx_drill', t: 151.0, duration: 5.0, type: 'onomatopoeia', origin: [7.6, 3.6, 0.5], color: 0xffbe38, scale: 1.15, label: 'ズガーン' },
  { id: 'vfx_a3_chrono', t: 169.5, duration: 16.5, type: 'chronoCone', origin: [0, 0, -0.5], color: 0x52ffaa, secondaryColor: 0xdba94c, scale: 1.35 },
  { id: 'vfx_a3_sfx_chrono', t: 171.0, duration: 5.5, type: 'onomatopoeia', origin: [-3.4, 4.4, 3.5], color: 0x52ffaa, scale: 1.1, label: 'ドドド' },
  { id: 'vfx_a3_rush_left', t: 188.0, duration: 9.5, type: 'barrageClash', origin: [-5.6, 0.5, -4.4], color: 0xff5a2c, secondaryColor: 0x4bffb8, scale: 1.45 },
  { id: 'vfx_a3_rush_right', t: 190.0, duration: 9.5, type: 'barrageClash', origin: [5.4, 0.5, -4.6], color: 0x32f0ff, secondaryColor: 0xffaa22, scale: 1.45 },
  { id: 'vfx_a3_finish_wave', t: 198.0, duration: 5.5, type: 'shockwave', origin: [0, 0.2, -5.0], color: 0xebd08c, secondaryColor: 0x32f0ff, scale: 1.8 },

  // Act IV Final Boss Memen Cataclysm
  { id: 'vfx_a4_memen_drop', t: 213.0, duration: 8.5, type: 'standAuraBurst', origin: [0, 0.5, -5.4], color: 0xff2b14, secondaryColor: 0xf0b53e, scale: 2.2 },
  { id: 'vfx_a4_sfx_menacing', t: 217.0, duration: 7.5, type: 'onomatopoeia', origin: [4.8, 5.2, -4.8], color: 0xff2b14, scale: 1.55, label: 'ゴゴゴ' },
  { id: 'vfx_a4_cataclysm1', t: 230.0, duration: 12.0, type: 'memenCataclysm', origin: [0, 0.5, -5.0], color: 0xff2b14, secondaryColor: 0xf0b53e, scale: 1.45 },
  { id: 'vfx_a4_team_barrier', t: 261.0, duration: 10.0, type: 'westBarrier', origin: [-3.2, 0, 0.2], color: 0x4bffb8, scale: 1.25 },
  { id: 'vfx_a4_team_drill', t: 263.0, duration: 9.0, type: 'drillQuake', origin: [3.8, 0, -1.8], color: 0xffaa22, scale: 1.2 },
  { id: 'vfx_a4_team_chrono', t: 274.0, duration: 10.0, type: 'chronoCone', origin: [0, 0, -2.6], color: 0x52ffaa, secondaryColor: 0xdba94c, scale: 1.25 },
  { id: 'vfx_a4_clash_boss', t: 276.0, duration: 9.0, type: 'barrageClash', origin: [0, 1.0, -3.2], color: 0xff5a2c, secondaryColor: 0xff2b14, scale: 1.75 },
  { id: 'vfx_a4_cataclysm2', t: 286.0, duration: 13.0, type: 'memenCataclysm', origin: [0, 0.8, -4.4], color: 0xff2210, secondaryColor: 0xffb830, scale: 1.85 },
  { id: 'vfx_a4_sfx_boom', t: 286.5, duration: 6.0, type: 'onomatopoeia', origin: [-5.5, 4.8, -3.5], color: 0xff3b1f, scale: 1.5, label: 'バァーン!' },

  // Act V Final Awakening & Defeat of Memen
  { id: 'vfx_a5_awaken_a', t: 311.0, duration: 9.5, type: 'standAuraBurst', origin: [-1.6, 0, 6.8], color: 0xffc83b, secondaryColor: 0xff492c, scale: 1.65 },
  { id: 'vfx_a5_awaken_m', t: 311.5, duration: 9.5, type: 'standAuraBurst', origin: [1.6, 0, 6.8], color: 0x62f5ff, secondaryColor: 0xffffff, scale: 1.65 },
  { id: 'vfx_a5_twin_beam', t: 325.0, duration: 10.5, type: 'awakeningBeam', origin: [0, 0.6, 2.2], target: [0, 1.2, -4.8], color: 0xffb838, secondaryColor: 0x3ef0ff, scale: 1.35 },
  { id: 'vfx_a5_final_clash', t: 328.5, duration: 8.0, type: 'barrageClash', origin: [0, 1.2, -3.6], color: 0xffd058, secondaryColor: 0x3ef0ff, scale: 2.1 },
  { id: 'vfx_a5_sfx_final', t: 329.0, duration: 6.5, type: 'onomatopoeia', origin: [4.6, 4.2, -2.5], color: 0xffd85c, scale: 1.45, label: 'オラァ!!' },
  { id: 'vfx_a5_memen_shatter', t: 336.0, duration: 8.5, type: 'memenCataclysm', origin: [0, 1.0, -5.2], color: 0xffd870, secondaryColor: 0xff4422, scale: 1.9 },
] as const;

export const VISUAL_GRADE_CUES: readonly VisualGradeCue[] = [
  // Act I JoJo dramatic color shifts on protagonist Stand poses
  { start: 33.5, end: 37.5, hueShift: 0.48, saturation: 1.38, speedlines: 0.55, chromatic: 0.25 },
  { start: 41.0, end: 44.5, hueShift: -0.52, saturation: 1.35, speedlines: 0.5, chromatic: 0.25 },
  // Act II intense Stand clashes
  { start: 68.5, end: 74.5, radialBlur: 0.35, speedlines: 0.72, chromatic: 0.35 },
  { start: 103.0, end: 108.0, hueShift: 0.22, saturation: 1.25, chromatic: 0.3, shockScreen: { x: 0.5, y: 0.5, strength: 0.45 } },
  // Act III Ally entrances & Chrono Conical bullet-time!
  { start: 130.5, end: 134.0, hueShift: -0.65, saturation: 1.4, flash: 0.4, speedlines: 0.65, shockScreen: { x: 0.5, y: 0.5, strength: 0.65 } },
  { start: 149.5, end: 153.5, radialBlur: 0.35, chromatic: 0.35, speedlines: 0.6 },
  { start: 169.5, end: 183.0, hueShift: 1.15, saturation: 1.25, chromatic: 0.22, timeScale: 0.45 },
  { start: 189.0, end: 199.0, radialBlur: 0.42, speedlines: 0.85, chromatic: 0.45 },
  // Act IV Memen arrival & world-shattering Cataclysm
  { start: 213.0, end: 221.0, hueShift: -1.35, saturation: 1.45, chromatic: 0.4, speedlines: 0.45 },
  { start: 230.0, end: 236.0, radialBlur: 0.5, chromatic: 0.6, flash: 0.55, speedlines: 0.85, shockScreen: { x: 0.5, y: 0.45, strength: 0.9 } },
  { start: 274.0, end: 283.0, hueShift: 0.85, saturation: 1.3, radialBlur: 0.35, speedlines: 0.75 },
  { start: 286.0, end: 294.0, hueShift: -1.6, saturation: 1.55, radialBlur: 0.6, chromatic: 0.75, flash: 0.7, speedlines: 0.95, shockScreen: { x: 0.5, y: 0.48, strength: 1.0 } },
  // Act V Ultimate Awakening & Final Defeat of Memen
  { start: 311.0, end: 318.0, hueShift: 0.35, saturation: 1.42, radialBlur: 0.38, speedlines: 0.75, flash: 0.35 },
  { start: 325.0, end: 336.0, hueShift: 0.72, saturation: 1.48, radialBlur: 0.58, chromatic: 0.65, speedlines: 1.0, shockScreen: { x: 0.5, y: 0.5, strength: 0.85 } },
  { start: 336.0, end: 340.5, flash: 0.82, chromatic: 0.55, radialBlur: 0.45, shockScreen: { x: 0.5, y: 0.5, strength: 1.0 } },
] as const;

export function getActiveAct(t: number): ActDefinition {
  for (const act of STORY_ACTS) {
    if (t >= act.start && t < act.end) return act;
  }
  return STORY_ACTS[STORY_ACTS.length - 1]!;
}

export function getActiveSubtitle(t: number): SubtitleCue | null {
  for (const cue of SUBTITLE_CUES) {
    if (t >= cue.start && t < cue.end) return cue;
  }
  return null;
}

export function getActiveEyeCatch(t: number): EyeCatchCue | null {
  for (const cue of EYECATCH_CUES) {
    if (t >= cue.start && t < cue.end) return cue;
  }
  return null;
}

export function evaluateVisualGrade(t: number): {
  hueShift: number;
  saturation: number;
  radialBlur: number;
  chromatic: number;
  speedlines: number;
  flash: number;
  shockStrength: number;
  shockPhase: number;
  shockCenterX: number;
  shockCenterY: number;
} {
  let hueShift = 0;
  let saturation = 1.08;
  let radialBlur = 0;
  let chromatic = 0;
  let speedlines = 0;
  let flash = 0;
  let shockStrength = 0;
  let shockPhase = 0;
  let shockCenterX = 0.5;
  let shockCenterY = 0.5;

  for (const cue of VISUAL_GRADE_CUES) {
    if (t >= cue.start && t <= cue.end) {
      const span = Math.max(0.01, cue.end - cue.start);
      const u = (t - cue.start) / span;
      // Smooth fade-in and fade-out envelope
      const env = Math.min(1, u * 5) * Math.min(1, (1 - u) * 5);
      const flashEnv = Math.max(0, 1 - u * 4.2);

      if (cue.hueShift) hueShift += cue.hueShift * env;
      if (cue.saturation) saturation = Math.max(saturation, 1.08 + (cue.saturation - 1.08) * env);
      if (cue.radialBlur) radialBlur = Math.max(radialBlur, cue.radialBlur * env);
      if (cue.chromatic) chromatic = Math.max(chromatic, cue.chromatic * env);
      if (cue.speedlines) speedlines = Math.max(speedlines, cue.speedlines * env);
      if (cue.flash) flash = Math.max(flash, cue.flash * flashEnv);
      if (cue.shockScreen) {
        shockStrength = Math.max(shockStrength, cue.shockScreen.strength * (1 - u));
        shockPhase = u * 0.95;
        shockCenterX = cue.shockScreen.x;
        shockCenterY = cue.shockScreen.y;
      }
    }
  }

  return {
    hueShift,
    saturation,
    radialBlur,
    chromatic,
    speedlines,
    flash,
    shockStrength,
    shockPhase,
    shockCenterX,
    shockCenterY,
  };
}
