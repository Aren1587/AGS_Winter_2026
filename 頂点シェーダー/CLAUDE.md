# CLAUDE.md — 頂点シェーダープロジェクト (AGS Winter 2026)

## プロジェクト概要

DxLib（Direct3D 11 モード）+ HLSL を使ったリアルタイム3Dアクションゲーム。頂点シェーダー・ピクセルシェーダーの実装が主目的。
エフェクトに Effekseer（EffekseerForDXLib）を使用している。
斬撃によるメッシュ切断（MeshCutter）、ジャストシノギ（パリィ）時の衝撃波、斬撃発光などの演出を実装している。

## ビルド方法

Visual Studio でソリューションファイルを開いてビルドする。

```
BaseProject.sln
```

- 構成: Debug / Release
- プラットフォーム: x64
- ビルド成果物: `BaseProject.exe`（プロジェクトルートに出力）
- HLSL は `.vcxproj` の `FxCompile` でビルド時にコンパイルされ、`Data/Shader/{ファイル名}.cso` に出力される

## ディレクトリ構成

```
頂点シェーダー/
├── Src/
│   ├── Application.cpp/h       # シングルトン・アプリケーション本体（DxLib/Effekseer初期化、メインループ、パス定数）
│   ├── main.cpp/h              # エントリーポイント
│   ├── Manager/                # 各種マネージャー
│   │   ├── Camera              # カメラ制御
│   │   ├── InputManager        # キーボード入力
│   │   ├── Padinput            # パッド入力
│   │   ├── Resource / ResourceManager  # リソース管理（ロードとキャッシュ）
│   │   └── SceneManager        # シーン遷移管理（Fader・Cameraを保持）
│   ├── Scene/                  # シーン（すべて SceneBase を継承）
│   │   ├── TitleScene
│   │   ├── GameScene
│   │   ├── PauseScene
│   │   ├── GameClear
│   │   └── GameOverScene
│   ├── Object/                 # ゲームオブジェクト
│   │   ├── ActorBase           # アクター基底クラス
│   │   ├── Player / Enemy / Sword / Stage / Planet
│   │   ├── SkyDome             # シェーダーで描く空（モデル・画像なし、SkyPS使用）
│   │   ├── CutEffect           # 斬撃瞬間の演出（閃光ライン・火花・血しぶき・画面フラッシュ）
│   │   └── Common/             # 共通コンポーネント
│   │       ├── AnimationController
│   │       ├── Collider / Capsule
│   │       ├── Transform
│   │       ├── SpeechBalloon   # 吹き出し表示
│   │       └── Dxfileloader.h
│   ├── MeshCutter/             # メッシュ切断・破片の物理と描画（MeshCut / MeshCutter）
│   ├── Renderer/               # 描画系
│   │   ├── VertexRenderer / VertexMaterial   # モデル描画用 VS/PS の設定
│   │   ├── PixelRenderer / PixelMaterial     # ポストエフェクト・全画面描画用 PS の設定
│   │   ├── SlashGlow           # 斬撃ラインが敵を横切る部分を加算合成で光らせる
│   │   └── Shockwave           # ジャストシノギ時の衝撃波（空間歪みリング・閃光・稲妻・火花）
│   ├── Shader/                 # HLSLシェーダー
│   │   ├── Common/
│   │   │   ├── VertexToPixelHeader.hlsli     # VS→PS 受け渡し構造体
│   │   │   ├── Vertex/  (CommonShader3DHeader / VertexInput / VertexInputType / VertexShader3DHeader)
│   │   │   └── Pixel/   (PixelShader2DHeader / PixelShader3DHeader)
│   │   ├── Vertex/             # モデル用 VS/PS
│   │   │   ├── StandardShaderVS / PS
│   │   │   ├── MetalModelVS / PS
│   │   │   ├── WaterVS / PS
│   │   │   ├── GateVS / PS
│   │   │   ├── RimShaderVS / PS
│   │   │   ├── BloodVS / PS
│   │   │   ├── SlashGlowVS / SlashGlow1FrameVS / SlashGlow8FrameVS / SlashGlowPS（共通部は SlashGlowVS.hlsli）
│   │   │   └── VertexShader / PixelShader
│   │   └── PostEffect/         # ポストエフェクト・全画面PS
│   │       ├── LensDistortion.hlsl
│   │       ├── Monotone.hlsl
│   │       ├── ScanLine.hlsl
│   │       ├── Vignette.hlsl
│   │       ├── Shockwave.hlsl
│   │       └── SkyPS.hlsl
│   ├── Common/                 # 汎用ユーティリティ
│   │   ├── Fader
│   │   ├── Quaternion
│   │   ├── Vector2
│   │   └── RisingUI.h          # メニュー描画ヘルパー（ヘッダーのみ）
│   └── Utility/
│       └── AsoUtility          # 数学・汎用関数
└── Data/
    ├── Image/     # テクスチャ
    ├── Model/     # 3Dモデル（.mv1）。Player のアニメーションは Model/Player/ に個別ファイルで配置
    ├── Effect/    # Effekseerエフェクト
    └── Shader/    # コンパイル済みシェーダー（.cso、ビルド時に自動生成）
```

## アーキテクチャ

- **Application**: シングルトン。ウィンドウ・DxLib(D3D11)・Effekseerの初期化、メインループ管理。`PATH_IMAGE` / `PATH_MODEL` / `PATH_EFFECT` / `PATH_SHADER` のパス定数を持つ
- **SceneManager**: シーン遷移を管理。`SCENE_ID`（TITLE / GAME / CLEAR / PAUSE / GAME_OVER）で切り替え。各シーンは `SceneBase` を継承
- **ResourceManager**: テクスチャ・モデルのロードとキャッシュ。新しいリソースは `ResourceManager.cpp` に登録する
- **VertexMaterial / VertexRenderer**: `.cso` 名を指定してモデル用の VS/PS と定数バッファを設定し描画
- **PixelMaterial / PixelRenderer**: `.cso` 名を指定して全画面（ポストエフェクト）用の PS と定数バッファを設定し描画
- **ActorBase**: ゲームオブジェクトの基底クラス。Transform・Colliderを持つ

## コーディング規約

- マネージャー類はシングルトンパターン（`CreateInstance()` で生成、`GetInstance()` 経由でアクセス）
- ファイル名はPascalCase（例: `SceneManager.cpp`）
- シェーダーファイルの命名: `{オブジェクト名}VS.hlsl` / `{オブジェクト名}PS.hlsl`
- 頂点シェーダーとピクセルシェーダーは対になっている（ポストエフェクトは PS のみ）

## キー入力の追加・削除

- `InputManager` は `InputManager::Init()`（`Src/Manager/InputManager.cpp`）で `Add(KEY_INPUT_xxx)` 登録したキーしか判定しない。登録していないキーは `IsNew` / `IsTrgDown` などが常に false になる
- **新しいキーを使うときは、使う側のコードに加えて `InputManager.cpp` の `Init()` にも `Add` を書くこと**（デバッグ用キーも同じ）
- **キーを使わなくなったときは、`InputManager.cpp` の `Add` も消すこと**（ほかのファイルで同じキーを使っていないか grep で確認してから消す）

## デバッグ処理

- **デバッグ用の処理は Release ビルドに持ち込まないこと**。必ず `#ifdef _DEBUG` 〜 `#endif // _DEBUG` で囲む
- 対象: デバッグ用キー入力（シーンスキップ・ウェーブスキップなど）、`printfDx` などのデバッグ表示、`TestDrawShadowMap` などの確認用描画、デバッグ用の変数・関数
- デバッグ用キーの `InputManager.cpp` への `Add` も `#ifdef _DEBUG` で囲む
- 既存の例: `GameScene::UpdateDebugInput()` は中身全体が `#ifdef _DEBUG` で囲まれている。GameScene のデバッグ用キーはここに追加する

## 文字コードに関する注意

- ソースファイルの文字コードが混在している（Shift-JIS のファイルと UTF-8 BOM 付きのファイルがある）
- 既存ファイルを編集するときは、そのファイルの元の文字コード・改行コードを保つこと（Shift-JIS のファイルを UTF-8 で保存すると日本語コメントが文字化けする）

## シェーダー開発メモ

- 頂点シェーダーとピクセルシェーダー間のデータ受け渡しは `VertexToPixelHeader.hlsli` の構造体を使う
- 共通の入力定義・定数バッファは `Shader/Common/Vertex/` と `Shader/Common/Pixel/` のヘッダーを include する
- シェーダーコンパイル済みファイルは `Data/Shader/` に出力される（読み込みは `Application::PATH_SHADER + "xxx.cso"`）
- 新しいシェーダーを追加したら `.vcxproj` と `.vcxproj.filters` への登録が必要。`FxCompile` の `ShaderType`（Vertex/Pixel）と `ObjectFileOutput`（`$(ProjectDir)/Data/Shader/%(Filename).cso`）を全構成で設定すること
- `Data/Shader/` には過去のシェーダーの `.cso`（StdModel / ToonModel / NoTexModel など）も残っているが、対応する `.hlsl` は Src にない

## ブランチ

- `main`: 安定版
- `addNomo`: 開発ブランチ（野本担当分）
