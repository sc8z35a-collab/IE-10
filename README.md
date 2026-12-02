# 村奥ノ審判 — VOXEL STAND CHRONICLES: IE-10

POCO F7（Snapdragon 8s Gen 4 / Adreno 825 / 6.83" 2772×1280 120Hz AMOLED / HyperOS 3 / Android 16〜17以降）以上のスマートフォンでの横画面全画面再生に向けて設計した、**6分間（360秒）・5幕構成の高密度マイクロボクセル・スタンドバトルシネマ**です。

## v3.0.0 ネイティブ Android APK 版（C++20 / Android NDK r28 / Vulkan 1.3 直叩き）

ブラウザ制約（サンドボックス・Brave Shields・URLバー・Android 16 高度な保護機能での WebGPU 無効化・JS GC）を完全に外し、Adreno 825 のハードウェア性能を直接引き出す **ネイティブ `arm64-v8a` Vulkan 1.3 APK** を構築しました。

### 主な技術仕様（Native Vulkan 1.3 Edition）
- **163,958 マイクロボクセル＆全10体＋10スタンド完全再現**
  - 6方向隠面除去＋4近傍コーナーAO＋空間マイクロジッターを備えた C++20 ボクセルメッシャーにより、鳥居・古社・渓流・木造太鼓橋・狛犬・注連縄・民家・杉林・浮遊岩盤、および全10キャラクター＋全10スタンド（メメンの四腕スタンド『アポカリプス・メメント』含む）＋3D カタカナ擬音（`ゴゴゴ`/`ドドド`/`オラァ`等）を立体構築。
- **GPU Compute 3D 空間ライティング（簡易 VXGI：32×16×32 RGBA16F 3D Volume）**
  - `vxgi_inject.comp` + `vxgi_blur.comp` により、最大24灯のスタンド発光・石灯籠・VFXビーム・溶岩亀裂・空の裂け目の色を 3D ラジアンス格子へリアルタイム注入・空間拡散し、周辺ボクセルへ色滲み（間接反射）を適用。
- **GPU Compute 65,536 ボクセル破壊パーティクル（`debris_sim.comp`）**
  - 65,536 個の破壊片・火の粉・紅葉を永続 SSBO 上で並列物理演算（反重力渦巻き・衝撃波インパルス・床反発・カメラ近接レンズガード・夜明け収束）し、単一インスタンスドローコールで描画。
- **6パス Vulkan 1.3 シネマティック・レンダリングパイプライン＋Android Pre-Rotation**
  - 2048×2048 9タップ回転ポアソン PCF ソフトシャドウ → HDR Cook-Torrance GGX PBR＋3D VXGI → 半解像度選択的 HDR ブルーム＋深度ベース8方向 SSAO → ACES Filmic トーンマップ・被写界深度・衝撃波リップル・色収差・ラジアルブラー・ジョジョ風カラーグレーディング・集中線。
  - Qualcomm/Android 公式推奨の **Vulkan Swapchain Pre-Rotation** に対応し、縦ネイティブパネル（POCO F7）上の SurfaceFlinger 回転合成負荷を排除。
- **フレーム時間連動 DRS ＆サーマル縮退＋ネイティブ 120Hz 横全画面**
  - `preferredRefreshRate = 120f`・`LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS`・`BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE` でノッチ端まで完全没入横全画面表示。GPU フレーム時間に応じて DRS（70%〜100%）と破壊片比率を自動制御。
- **ハードウェア 60fps 映像＋48kHz ステレオ音声 MP4 録画（`DirectorVideoRecorder`）**
  - Vulkan ポストパス出力を `MediaCodec` H.264 入力 Surface へ GPU 直送し、`AAudio` 低遅延合成と同一の 48kHz ステレオ BGM/SE PCM を AAC-LC（192kbps）へ同時エンコードして `Movies/IE-10/` へ MP4 保存。
- **Android 15/16/17+ 必須 16 KB ページサイズ ELF アライメント準拠**
  - NDK r28 (`28.2.13676358`) + `-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON` + `-Wl,-z,max-page-size=16384` + `useLegacyPackaging = false` により、`zipalign -c -P 16 -v 4` および `LOAD Align 0x4000` を検証済み。

### POCO F7 実機へのインストール手順
1. GitHub リポジトリの **Releases**（`v3.0.0-vulkan-apk`）または Actions アーティファクトから `IE-10-VoxelStandChronicles-v3.0.0-arm64-v8a.apk` をダウンロードします。
2. ファイルマネージャーから APK をタップし、HyperOS 3 の「提供元不明のアプリのインストール」を許可してインストールします。
3. アプリアイコン **IE-10 Voxel Chronicles** を起動すると自動で横画面フルスクリーンになり、タイトル画面から「物語を再生（6分間・横全画面）」をタップして再生できます。

---

## 登場人物・スタンド一覧（10体・オリジナルオマージュ設計）

| 陣営 | キャラクター | スタンド名 | 主な能力・VFX |
| --- | --- | --- | --- |
| 主人公 | **アソルト** | 『クリムゾン・オーバードライブ』 | 超人的な体術＋衝撃の運動エネルギーを連鎖増幅する超音速連打ラッシュ・最終覚醒 |
| 主人公の親友 | **メンション** | 『アジュール・リゾナンス』 | 超反射体術＋空間座標を共鳴リンクする瞬時転移・アソルトとの極限連動 |
| 味方（途中加入） | **西面** | 『ウエスト・ホライゾン』 | 全衝撃を西方位相へ偏向反射する六角翡翠防壁＆空間断層斬撃 |
| 味方（途中加入） | **ぎーる乱掘** | 『ディープ・ドリラー・ギール』 | 双腕超回転ボクセルドリルによる地殻破砕＆岩柱隆起 |
| 味方（途中加入） | **こにかん** | 『クロノ・コニカル』 | 円錐領域内の時間流速を極限遅延させる真鍮歯車・バレットタイム結界 |
| メメン部下 | **真木瑠偉** | 『スカーレット・スパイア』 | 紅結晶の棘柱を戦場へ連続射出する穿孔スタンド |
| メメン部下 | **聡明** | 『ロジック・プリズム』 | 浮遊多面体プリズムによる多角屈折レーザー包囲網 |
| メメン部下 | **ディスクライ** | 『ファントム・ディスクライ』 | 空間距離感を狂わせ死角から斬撃を放つ単眼隠密スタンド |
| メメン部下 | **メル里香** | 『メルト・セレナーデ』 | 触れた大地と物質を灼熱の桜溶岩へ融解爆散させる高熱波動 |
| 最強ボス | **メメン** | 『アポカリプス・メメント』 | 大地・空間・物質をボクセル単位で崩壊浮遊させる世界最恐の四腕破壊スタンド |

## 5幕構成（計 06:00 / 360秒）

1. **第一幕（00:00〜01:00）**: 村奥の異変とアソルト＆メンションの超人疾走・スタンド顕現
2. **第二幕（01:00〜02:10）**: メメン四天王（真木瑠偉・聡明・ディスクライ・メル里香）の襲撃と包囲戦
3. **第三幕（02:10〜03:30）**: 西面・ぎーる乱掘・こにかんの参戦と5対4の逆転共闘
4. **第四幕（03:30〜05:10）**: 最強ボス・メメン降臨と『アポカリプス・メメント』による終末総力戦
5. **第五幕（05:10〜06:00）**: アソルト＆メンション最終覚醒・メメン撃破と夜明けのエピローグ

## ディレクトリ構成

```text
android/                          # Native Vulkan 1.3 Android APK プロジェクト (API 36 / NDK r28 / arm64-v8a)
├── app/src/main/cpp/
│   ├── core/Math3D.hpp           # Vulkan Clip [0,1] 行列・Three.js互換Euler・Linear色空間
│   ├── voxel/                    # VoxelGrid (隠面除去+AO), VoxelSceneBuilder (163,958ボクセル)
│   ├── story/                    # StoryDataGenerated.hpp (TS自動生成), StoryEngine (17ポーズ+12スタンド+カメラ)
│   ├── audio/                    # NativeSynthAudio (48kHzステレオAAudio＋バレットタイムLPF＋録画PCMリング)
│   ├── shaders/                  # 15本のGLSL 4.60 Vulkan 1.3シェーダ＋事前コンパイル済SPIR-Vヘッダ
│   ├── vulkan/VulkanRenderer.*   # 6パスVulkan 1.3 (VXGI/65k Debris/PCF Shadow/PBR/SSAO+Bloom/Pre-Rotation/MediaCodec)
│   └── android_bridge.cpp        # JNIブリッジ・DRS/サーマル制御・独立レンダースレッド
└── app/src/main/java/com/ie10/voxel/
    ├── MainActivity.kt           # 120Hz完全没入横全画面・日本語字幕/アイキャッチ・Stand-Camドック・タッチ操作
    ├── DirectorVideoRecorder.kt  # ハードウェア60fps H.264 + AAC MP4録画 (MediaCodec + MediaMuxer + MediaStore)
    ├── StoryMeta.kt              # assets/story_meta.json ローダ
    └── NativeEngine.kt           # JNI定義
native-qa/                        # Linux Mesa Lavapipe + VK_LAYER_KHRONOS_validation ヘッドレス描画検証ハーネス
scripts/                          # export_story_cpp.ts, compile_shaders.py, run_native_qa.py, verify_visual.py
src/                              # v1/v2 Three.js WebGPU ソースコード（ストーリー定義のSingle Source of Truth）
```

## ローカルビルド・検証コマンド

```bash
# 1. ストーリータイムラインの C++/JSON 同期＆全15 Vulkan 1.3 SPIR-V シェーダコンパイル＋Lavapipe 検証QA
node scripts/export_story_cpp.ts
python3 scripts/run_native_qa.py

# 2. Android arm64-v8a リリース APK ビルド
cd android && ./gradlew assembleRelease --no-daemon

# 3. 16 KB ページサイズアライメント＆署名検証
zipalign -c -P 16 -v 4 app/build/outputs/apk/release/app-release.apk
apksigner verify --verbose app/build/outputs/apk/release/app-release.apk
```