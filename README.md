# IE-10 CHRONICLES — 第二話『鋼鉄の断層』＆ 第一話『村奥ノ審判』

POCO F7（Snapdragon 8s Gen 4 / Adreno 825 / 6.83" 2772×1280 120Hz AMOLED / Android 16〜17+）などの横画面全画面再生に向けて設計した、**ネイティブ C++20 / Android NDK r28 / Vulkan 1.3 直叩き `arm64-v8a` APK** です。アプリ内で **第二話（デフォルト起動・6分間）** と **第一話（6分間・ボクセル版）** を自由に切り替えられます。

---

## v4.0.0 第二話『鋼鉄の断層』（6分間 / 360秒 · 12ステージ · 6連続リアルタイム戦闘）

第一話の課題（単一ステージ・物理破壊なし・ターン制テンポ・ボクセル限定表現）を全面刷新した独立エピソードモジュール（`android/app/src/main/cpp/ep2/`）です。

### 主な技術仕様（Episode 2 — High-Poly PBR & Real-Time Destruction）
- **12 独立マルチバイオーム・ステージ（各約30秒・高速カット遷移）**
  1. `ST 01` 雨夜のネオン繁華街（`00:00–00:28`） / `ST 02` 地下メトロ連絡通路（`00:28–00:58`） — **BATTLE 1: vs アイアン・ハウンド**
  2. `ST 03` 高層ガラスビル42階ロビー（`00:58–01:28`） / `ST 04` 崩落する海上大吊橋（`01:28–01:58`） — **BATTLE 2: vs クローム・エッジ**（西面合流）
  3. `ST 05` 重工業・溶鉱製鉄プラント（`01:58–02:28`） / `ST 06` 巨大重力ダム放水路（`02:28–02:58`） — **BATTLE 3: vs バルカン・フォージ**（ぎーる乱掘合流）
  4. `ST 07` 霧の渓谷・古社千本鳥居参道（`02:58–03:28`） / `ST 08` 地底玄武岩・結晶大鍾乳洞（`03:28–03:58`） — **BATTLE 4: vs ミスト・ヴェイル**（こにかん合流・五人集結）
  5. `ST 09` 暴風雨の国際コンテナ埠頭（`03:58–04:28`） / `ST 10` 超高層タワー屋上ヘリポート（`04:28–04:58`） — **BATTLE 5: vs レヴィアタン・ゼロ**
  6. `ST 11` 軌道エレベーター成層圏外殻（`04:58–05:28`） / `ST 12` 崩壊中枢コア＆軌道上の夜明け（`05:28–06:00`） — **BATTLE 6: vs シンギュラリティ・メメンΩ（四腕）**
- **非ターン制・同時リアルタイム近接戦闘＆解析2ボーン IK**
  - 約2.78ビート/秒の同時交錯（前腕パリィ＆カウンター・ダッキング＆アッパー・ハイキック吹っ飛ばし・空中迎撃・味方側面挟撃）と、両腕・両脚の解析2ボーン IK、3段スプリング布シミュレーション、8点軌跡リボン、ヒットストップ＆マイクロスローを実装。
- **構造接続グラフ連動の物理連鎖破壊＆65,536 GPU Compute 破片**
  - 全12ステージに合計460体の構造破壊ブロック（各ステージ32〜44体）を配置。荷重支持支柱（`supportIds[4]`）の破砕による上部梁・鳥居・コンテナの連鎖崩落、剛体反発・二次破片化・ドミノ衝突に加え、`ep2_debris_sim.comp` が最大8箇所の破壊/衝突座標から破片・火花・雨筋をリアルタイム生成。
- **高精細 PBR ポリゴン＆512×512×12 ミップマップ異方性テクスチャ配列**
  - 面取りボックス・旋盤回転体・解剖学的曲面による11体（味方5＋ボス6）と12建築ステージ（計58,692三角形）を構築。起動時に12マテリアルの 512×512 Albedo / Sobel Normal / ORM（10ミップ）を生成し、Cook-Torrance GGX PBR・16タップ回転ポアソン PCF シャドウ・16灯動的ポイントライト・3D VXGI・濡れクリアコート＆雨粒波紋で描画。
- **厳格なカメラ揺れゼロ設計（`EP2_CAMERA_SHAKE_AMPLITUDE = 0.0f`）**
  - 6角度×12ステージ＝72カットをすべて滑らかな C1/C2 ジンバル軌道で構成し、位置・回転・FOV の振動を一切排除。18,000サンプル（50Hz・全360秒）の自動不変量 QA にて `cameraShake = 0.0000`・`maxCamD2 = 0.00131` を検証。落下瓦礫によるカメラ遮蔽を防ぐフォアグラウンド視線ガードも搭載。
- **AAudio 低遅延マルチレイヤー戦闘オーディオ＋ハードウェア 60fps MP4 録画**
  - 6戦闘別ハイテンポ BGM と破壊材質別フォーリー（金属パリィ・ガラス粉砕・コンクリート崩落・衝撃波）をリアルタイム合成。`AAUDIO_USAGE_GAME` + ダブルバースト設定を採用し、`DirectorVideoRecorder` で第二話・第一話とも音声付き MP4 保存に対応。

---

## v3.0.x 第一話『村奥ノ審判』（ボクセル版・アプリ内切替で完全保持）

第一話（163,958 マイクロボクセル・全10キャラ＆10スタンド・5幕構成・6分間）もそのまま保持されており、タイトル画面または上部バーの `EP2 ⇄ EP1` ボタンでいつでも切替可能です。

### インストール・実行手順（Android 13〜17+ / `arm64-v8a`）
1. GitHub リポジトリの **Releases**（`v4.0.0-ep2-vulkan-apk`）または Actions アーティファクトから `IE-10-VoxelStandChronicles-v4.0.0-ep2-arm64-v8a.apk` を取得します。
2. 端末へインストールして **IE-10 Voxel Chronicles** を起動すると横画面フルスクリーンで第二話タイトルが表示され、第二話・第一話の切替や 12ステージ／11ファイターカメラ／0.25x〜2.0x 速度切替／MP4 録画を操作できます。
3. 本アプリは完全オフライン動作（`INTERNET` 権限なし、`android:allowBackup="false"`）で、Android 15/16/17+ の 16 KB ページサイズアライメント（`NDK r28`・`-Wl,-z,max-page-size=16384`・`useLegacyPackaging = false`）に準拠しています。

---

## ディレクトリ構成

```text
android/                          # Native Vulkan 1.3 Android APK プロジェクト (API 36 / NDK r28 / arm64-v8a)
├── app/src/main/assets/
│   ├── story_meta_ep2.json       # 第二話メタデータ（12ステージ・11ファイター・9アイキャッチ・37字幕）
│   └── story_meta.json           # 第一話メタデータ（5幕・10キャラ・10アイキャッチ・38字幕）
├── app/src/main/cpp/
│   ├── core/Math3D.hpp           # Vulkan Clip [0,1] 行列・Euler・Linear色空間
│   ├── ep2/                      # 第二話モジュール (PbrTextureBank, PbrMeshBuilder, Ep2Engine)
│   ├── voxel/                    # 第一話ボクセルモジュール (VoxelGrid, VoxelSceneBuilder)
│   ├── story/                    # 共通FrameUBO/FrameSceneOutput・第一話 StoryEngine
│   ├── audio/                    # NativeSynthAudio (Ep1/Ep2 BGM + 破壊フォーリー + AAudio + PCM録画リング)
│   ├── shaders/                  # 全19本のGLSL 4.60 Vulkan 1.3シェーダ＋CompiledShaders.hpp (SPIR-V)
│   ├── vulkan/VulkanRenderer.*   # Ep1/Ep2統合レンダラ (PBR 2D配列/16-tap PCF/VXGI/65k Debris/Pre-Rotation/MediaCodec)
│   └── android_bridge.cpp        # JNIブリッジ (EP2/EP1切替・DRS/サーマル制御・独立レンダースレッド)
└── app/src/main/java/com/ie10/voxel/
    ├── MainActivity.kt           # 120Hz没入横全画面・EP2/EP1切替・12ステージジャンプ・11ファイターカメラ
    ├── DirectorVideoRecorder.kt  # ハードウェア60fps H.264 + AAC MP4録画 (MediaCodec + MediaMuxer + MediaStore)
    ├── StoryMeta.kt              # story_meta_ep2.json / story_meta.json ローダ
    └── NativeEngine.kt           # JNI定義
native-qa/                        # Linux Mesa Lavapipe + VK_LAYER_KHRONOS_validation ヘッドレスQA＋18,000サンプル不変量検証
scripts/                          # export_story_cpp.ts, compile_shaders.py, run_native_qa.py, verify_visual.py
src/                              # v1/v2 Three.js WebGPU ソースコード（第一話ストーリー定義のSingle Source of Truth）
```

## ローカルビルド・検証コマンド

```bash
# 1. 第一話ストーリー同期＆全19 Vulkan 1.3 SPIR-V シェーダコンパイル＋Lavapipe 検証QA（Ep2 18,000サンプル不変量＆全12ステージ描画＋Ep1回帰確認）
node scripts/export_story_cpp.ts
python3 scripts/run_native_qa.py

# 2. Android arm64-v8a リリース APK ビルド
cd android && ./gradlew assembleRelease --no-daemon

# 3. 16 KB ページサイズアライメント＆署名検証
zipalign -c -P 16 -v 4 app/build/outputs/apk/release/app-release.apk
apksigner verify --verbose app/build/outputs/apk/release/app-release.apk
```