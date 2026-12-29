# WEVORA Render Debug Panel & 描画棚卸しレポート

UE 5.8.3 Win64 向けの描画テクニック名指しデバッグパネル・プリセットデータ・実測ベンチマーク・アセット棚卸しの記録。

## 概要

- **開閉キー**: `F10`（`AWEVORAPlayerController::ToggleRenderDebugPanel` / Shipping ビルド除外）
- **既定値不変**: パネルを開かない限り CVar・見た目・ゲームプレイ数値は一切変更しない。
- **完全復帰**: パネルを閉じる（または `Restore` / `PIE終了`）と、開いた時点でスナップショットした全 CVar を元の値へ復元する。
- **データ化プリセット**: `Low` / `Medium` / `High`（`UWEVORARenderPresetAsset` / `FWEVORARenderPresetData`）を将来の設定画面向けに定義。`High` は現行 `Config/DefaultEngine.ini` と一致。

## 実装ファイル

| ファイル | 役割 |
|---|---|
| `Source/WEVORA/Debug/WEVORARenderDebugTypes.h` | 見た目12 / 軽量化12 Enum、スイッチ定義、プリセット構造体・DataAsset |
| `Source/WEVORA/Debug/WEVORARenderDebugSubsystem.h/.cpp` | スナップショット/復元、6スイッチON/OFF＋Δfps計測、プリセット適用、Niagara品質切替 |
| `Source/WEVORA/Debug/WEVORARenderDebugWidget.h/.cpp` | Slateオーバーレイパネル（ヘッダー統計、プリセット、Niagara Q0-Q3、6スイッチ、24テクニック一覧） |
| `Source/WEVORA/WEVORAPlayerController.h/.cpp` | `F10` キーによるパネル開閉（非Shippingのみ） |
| `Source/WEVORA/Tests/WEVORARenderDebugTests.cpp` | カタログ24件・プリセット3種・6スイッチ切替/完全復元の自動テスト |
| `Scripts/audit_rendering_assets.py` | 読み取り専用 Nanite / VT / テクスチャ圧縮 / Niagara / マップ構成棚卸し |
| `Scripts/benchmark_render_maps.ps1` | D3D12 CSV Profiler ベンチマーク実行スクリプト |

## 1. D3D12 基準ベンチマーク（RTX 3080 Ti / 1280×720）

CSV Profiler (`Profile(*.csv)`、先頭30フレーム除外後の平均)。

| 条件 / マップ | 平均 fps | フレーム ms | Game ms | Render ms | GPU ms | DrawCall | Primitives | Niagara粒子数 | 備考 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `L_CombatPlayground` (Baseline) | **122.7** | 8.15 | 2.75 | 8.14 | 7.28 | 104.05 | 202,201 | 0 | Fog/PPボリュームなし |
| `L_SoloArenaPrototype` (Baseline) | **124.7** | 8.02 | 2.37 | 8.01 | 7.14 | 64.05 | 176,328 | 0 | Fog/PPボリュームなし |
| `Lvl_ThirdPerson` (Baseline) | **93.4** | 10.71 | 2.60 | 10.70 | 9.89 | 104.28 | 185,260 | 0 | VolumetricCloud / Fog / PP / WP あり |
| `L_CombatPlayground` (Low Preset) | **125.2** | 7.99 | 2.41 | 7.96 | 7.12 | 104.10 | 202,207 | 0 | 変更後比較（下記注記参照） |

> **POP! モードについて**: `main` ブランチには POP! 専用 `.umap` は存在しません（`feat/pop-balloon-mode` ブランチにて `L_CombatPlayground` / `L_SoloArenaPrototype` 上で `B` キー起動するモード）。未マージのため、実測3マップは `main` 上で起動可能な `L_CombatPlayground` / `L_SoloArenaPrototype` / `Lvl_ThirdPerson` を計測しています。

> **Low Preset 差が小さかった理由**: `L_CombatPlayground` はすでに静的メッシュ28個・DrawCall 104・Fog/PPなしと非常に軽量であり、かつ `t.MaxFPS 0` でも RenderThread が約 8.0ms（約125fps）で頭打ちとなっています。また `r.DynamicGlobalIlluminationMethod` / `r.Shadow.Virtual.Enable` など一部CVarはコマンドライン起動時やシェーダー再初期化を伴います。実プレイ負荷（VolumetricCloud/Fogありの `Lvl_ThirdPerson` や今後のNiagara本実装後）でより大きな差分が出る想定です。

## 2. デバッグパネル骨格＋6スイッチ

| スイッチ名 | 対応 CVar | ON値 | OFF値 | 現行既定 |
|---|---|---:|---:|---|
| Lumen GI | `r.DynamicGlobalIlluminationMethod` | `1` | `0` | `1` (ON) |
| Lumen Reflection | `r.ReflectionMethod` | `1` | `0` | `1` (ON) |
| VSM (Virtual Shadow Maps) | `r.Shadow.Virtual.Enable` | `1` | `0` | `1` (ON) |
| Volumetric Fog | `r.VolumetricFog` | `1` | `0` | `1` (ON) |
| Motion Blur | `r.MotionBlurQuality` | `4` | `0` | `0` (OFF) |
| Ambient Occlusion (AO) | `r.AmbientOcclusionLevels` | `-1` (Auto) | `0` | `-1` (ON) |

各スイッチ切替後、約15フレームのウォームアップ＋20フレーム平均で `Δfps`（パネルを開いた基準との差）をパネル上に表示します。

## 3. 見た目12テクニック / 軽量化12テクニック棚卸し

### 見た目 12テクニック

1. **Procedural Noise**: Partial（マテリアル側で必要時利用）
2. **Normal Maps**: ON (Dynamic) — `r.NormalMapsForStaticLighting=False`（動的ライティング用）
3. **Roughness**: ON — `r.ReflectionEnvironmentLightmapMixBasedOnRoughness=True`
4. **Ambient Occlusion**: ON (Auto) — パネルスイッチ対象
5. **HDRI Sky**: ON — `r.SupportSkyAtmosphere=True` + `SkyLight`
6. **Soft Shadows**: ON (VSM) — パネルスイッチ対象
7. **Planar Reflection**: Lumen代替 — `r.ReflectionMethod=1`（Planar不使用）
8. **Subsurface Scattering**: Substrate有効 — `r.Substrate=True`（SSS専用アセットなし）
9. **Particles (Niagara)**: Hook Ready — 下記棚卸し参照
10. **Volumetric Light**: ON — パネルスイッチ対象（`r.VolumetricFog`）
11. **Motion Blur**: OFF — 既定 `False`、パネルで ON 比較可
12. **Color Grade**: ToneMap — `r.DefaultFeature.AutoExposure=False`

### 軽量化 12テクニック

1. **Frustum Culling**: ON（UE標準）
2. **Light Baking**: OFF — Lumen前提のため `r.AllowStaticLighting=False`（無理に入れない方針）
3. **Mesh Quantization (Nanite)**: Project ON — `/Game` 13メッシュ中 11 ON / 2 OFF
4. **Procedural Generation (PCG)**: N/A（未導入）
5. **Instancing**: Engine標準自動インスタンシング
6. **LOD**: Engine標準（全静的メッシュ `num_lods=1`）
7. **Texture Compression / VT**: VT Project ON / 個別テクスチャ 0/15 ON（下記不統一あり）
8. **Occlusion Culling**: ON — `r.AllowOcclusionQueries=True`
9. **Object Pooling**: Partial（弾/Burst 上限 48/32 あり、プール未導入）
10. **Spatial Partitioning (World Partition)**: Map依存（`Lvl_ThirdPerson` のみ WP、Arena系は単一レベル）
11. **Shader Simplification**: Baseline（`RoughDiffuse` / `EnergyConservation` OFF）
12. **Asset Streaming**: `r.TextureStreaming=True` / `r.MeshStreaming=False`

## 4. Niagara 棚卸し

| 要素 | ブランチ | 実NiagaraSystem | 現在の表現 | 粒子数 | 半透明面積 |
|---|---|---|---|---:|---|
| 編む（Weaving） | `main` | 0件（Hookあり） | `PointLight` + 画面トレイル（最大128点） | 0 | 0（Opaque/UI） |
| 発射（Cast/Projectile） | `main` | 0件（Hookあり） | `StaticMesh` + `M_AttackEffect`（`BLEND_OPAQUE`, `MSM_UNLIT`） | 0 | 0 |
| Bind | `feat/combat-alpha-special-bind`（未マージ） | 0件 | `BindLight` + マーカーMesh（`M_AttackEffect`再利用） | 0 | 0 |
| POP! | `feat/pop-balloon-mode`（未マージ） | 0件 | 風船Mesh + 紐Mesh（`M_AttackEffect`再利用） | 0 | 0 |

- `/Game` 全体に存在する NiagaraSystem 3件はいずれもテンプレート/Variant用（`NS_JumpPad`, `NS_Damage`, `NS_Jump_Trail`）。
- デバッグパネルから `fx.Niagara.QualityLevel`（Q0〜Q3）および `r.EmitterSpawnRateScale` を一時切替でき、今後の本VFX投入時に即座に負荷比較できます。

## 5. Nanite / Virtual Texturing / テクスチャ圧縮設定の確認と不統一

`Scripts/audit_rendering_assets.py` の結果（`/Game` 全件、読み取り専用。既定アセット保護のため自動変更は未実施）：

- **StaticMesh (13件)**: Nanite ON **11件** / OFF **2件**（`SM_CircularBand`, `SM_CircularGlow`）
- **Texture2D (15件)**: VT ON **0件** / OFF **15件**
- **圧縮設定内訳**: `TC_DEFAULT` 9 / `TC_NORMALMAP` 4 / `TC_MASKS` 1 / `TC_GRAYSCALE` 1
- **見つかった不統一（将来の統一候補）**:
  - `/Game/Characters/Mannequins/Textures/Manny/T_Manny_02_N` が **`TC_DEFAULT` / `TEXTUREGROUP_WORLD`**（他Normalマップは `TC_NORMALMAP` / `TEXTUREGROUP_CHARACTER_NORMAL_MAP`）
  - `/Game/Characters/Mannequins/Textures/Manny/T_Manny_02_MRA` が **`TEXTUREGROUP_WORLD`**（他MRAは `TEXTUREGROUP_CHARACTER_SPECULAR`）
  - `/Game/Characters/Mannequins/Textures/Manny/T_Manny_02_BN` のみ **4096×4096**（他は 1024×1024 / 512×512）

## 6. Low / Medium / High プリセット定義

| 項目 | Low（軽量優先） | Medium（バランス） | High（現行基準） |
|---|---:|---:|---:|
| Lumen GI (`r.DynamicGlobalIlluminationMethod`) | 0 (OFF) | 1 (ON) | 1 (ON) |
| Lumen Reflection (`r.ReflectionMethod`) | 0 (OFF) | 0 (OFF) | 1 (ON) |
| VSM (`r.Shadow.Virtual.Enable`) | 0 (CSM) | 0 (CSM) | 1 (VSM) |
| Volumetric Fog (`r.VolumetricFog`) | 0 (OFF) | 0 (OFF) | 1 (ON) |
| Motion Blur (`r.MotionBlurQuality`) | 0 (OFF) | 0 (OFF) | 0 (OFF) |
| AO (`r.AmbientOcclusionLevels`) | 0 (OFF) | 1 (Low) | -1 (Auto ON) |
| ScreenPercentage | 75% | 85% | 100% |
| Niagara Quality (`fx.Niagara.QualityLevel`) | 0 | 2 | 3 |
| Emitter Spawn Rate Scale | 0.35 | 0.70 | 1.00 |
| Scalability (`Shadow`/`Effects`/`PostProcess`) | 1 / 1 / 1 | 2 / 2 / 2 | 3 / 3 / 3 |

## 7. 検証結果

- **UE 5.8.3 Win64 Development Editor ビルド**: 成功（`Result: Succeeded`）
- **自動テスト (`WEVORA.*`)**: **61/61 成功**（失敗0。うち新規 `WEVORA.RenderDebug.CatalogAndPresets` / `WEVORA.RenderDebug.ToggleAndRestoreCVars` 2/2 成功）
- **アセット保護**: 既存 `.uasset` / `.umap` / `Config/*.ini` の変更なし。
- **未確認（人間確認待ち）**: 実PIE画面上での `F10` パネル視認性、マウス操作感、スイッチON/OFF時の見た目変化確認。
