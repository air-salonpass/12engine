# 戦闘VFX共通契約・引継ぎ（2026-11-11）

**エンジン側実装・検証完了。UI確認終了（以後入力しない）。** 確認用Editorは終了した。ゲーム側はUI確認を進めてよい。エンジン2ルートのみを変更し、2週間制作・参考hatakeは無変更。無許可pushなし。共通HLSLはゲーム側への初回取込み以降API・内容を変更していない。

## 共通HLSLの確定API

- `Rendering/Effects/ProceduralCombatVfx.hlsli`
- `float4 EvaluateCombatVfx(float2 uv, float progress, float kind, float seed, float3 tint)`
- UV0..1、progress=保存済みage/lifetime。終端1以上・負のprogress・範囲外UVは黒透明。seedは固定ID由来の有限float（0..65535へ縮める）。絶対時刻や描画ごとの乱数を増やさない。
- 非プリマルチHDR RGB＋alpha。加算ブレンドはSrcAlpha/One。One/OneならRGBへalphaを一度だけ掛ける。progressの終端fadeは関数内にある。呼出し側で重複して掛けると早く消える。
- Texture/register/includeなし。Pixel Shader用（輪郭AAにfwidth使用）。FXC ps_5_0・DXC ps_6_0でコンパイル成功。GPU間の画素完全一致は保証せず、戦闘の命中判定に使わない。
- UV+X=右、+Y=下。kind18は右へ進む核＋左の尾。反転・面の向きは呼出し側で指定する。
- kind0/2=着弾、1=上昇炎、3=溜め、4=風圧、5=通常打撃、6=必殺打撃、7=相殺、8=強い溜め、9=開いた輪、10=ラッシュ、11=パリィ、12=OD、13=赤紫炎、14=紫電、15=紫核、16=接近残光、17=連撃/とどめ、18=波動核/尾。色は常にtintで指定する。
- 依頼文では9=竜巻だったが、ゲームのCombatEffects.cppは9=ガード、4=竜巻の風圧だった。番号を変更せず9は中心を空けた衝撃の弧として実装した。
- SHA256: `9318DA8C299A771018D81B9170F30E806755F56D211527F2B94F8BFC02481BBF`。両エンジンの同一性を確認済み。

## エンジン側の実装

両ルートの新規ファイル:

- Components/CombatVfxEmitterComponent.h: kind、寿命、固定seed、色、サイズ、強度、方向、繰返し、age/playing。
- Systems/CombatVfxSystem.h: deltaで一度だけ時間を更新。単発終了・loop余り時間・数値補正。
- Effects/CombatVfxSerialization.h: Scene/Prefab共通の設定JSON。age/playingは保存せずロードで先頭へ戻す。
- DirectX12/CombatVfxRenderer.h/.cpp: 6頂点の板へ共有関数を適用。HDRへ加算、深度は読むだけ、法線を保持。1024描画/フレーム、超過はdropped()へ。候補PSOが成功した場合だけ交換。
- resources/samples/CombatVfx/CombatVfx_Gallery.jscene と19単体Prefab、README。
- Documentation/COMBAT_VFX_GUIDE.md: 未経験者向けの操作・C++実装入口・保存・複製/Undo・確認・制限。
- Tools/CombatVfxTests: CPU/GPU回帰テスト、ContractTest.hlslはSM5/SM6コンパイル用ラッパー。

既存ファイルへの接続:

- NativePreview.h/.cpp: updateで時間更新、render_scene_imageでモデルの後に色RTV1枚＋既存DSVで描画。Inspectorと「表示・詳細」に追加・見本・プレビュー・再読込み。Scene/単体Prefab保存読込み、モデル無しEntityの複製・削除・Gizmo・Fに対応。通常Pauseは停止し、任意でPause中のVFXだけをプレビュー可能。DebugのHLSL監視は0.5秒間隔で安定した内容を2回観測し、GPU待ち後に差し替える。
- ScreenSpaceReflection.cpp: 深度を書かないVFXが空背景で消えていたため、空のHDRへVFX加算色を含める。NativePreviewのScene HDR背景クリアは0とした。
- Threading/AtomicJobWorker.cpp: thread_が他メンバー初期化前に走る起動競合を修正（constructor本体で開始）。stop通知もwaitと同じmutexを使い取りこぼしを防ぐ。実Editorの初期モデルLoadingが終わらずSceneを開けない問題で発見し、修正後Readyを確認。
- 3dgp.vcxproj/.filters、IMPLEMENTATION_MAP.md、.gitignore（生成物Build/CombatVfxのみ除外）。

既存差分は保持し、各ルートを個別に編集した。元ファイルのバックアップは各ルートtmp/CombatVfx_20261111、UI検証データはチーム側の同フォルダー。ゲーム固有のCombatEffectComponentやフォントはコピーしていない。

## 実施した検証

両エンジンの最終状態でJisakuEngine.sln x64 Debug/Releaseビルド成功。両ルートCombatVfxTests Debug/ReleaseともPASS。GPUテストは19種類×4時刻、有限HDR・局所的な形、深度遮蔽、寿命末尾、同入力の画素再現、無効HLSL後の画素保持、正常再読込み、描画上限、D3D12 Error/Corruption=0。CPUは設定往復・複製/Snapshot独立性・時間・数値補正・Worker起動直後投入64回と二度stopを確認。

Windows SDK 10.0.26100.0 FXC ps_5_0 / DXC ps_6_0で動的パラメーターの契約ラッパーをコンパイル成功。GPU描画一覧は各ルートBuild/CombatVfx/Atlas.ppm。チーム側にはAtlas.pngも生成した。

チーム側Debug Editorで目視: 初期モデルReady、見本のScene/Game表示（空背景も表示）、日本語Inspector、幅1.25→2.5の編集、Undoで1.25/Redoで2.5、VFX単体Prefab保存・再配置、20個VFXのScene保存・再読込みと幅2.5復元。検証ファイルはチームtmp/CombatVfx_20261111/VerifiedVfx.jprefab、VerifiedScene.jscene。個人側の目視操作は重複せず、ビルドとGPUテストで確認。保存時監視のUIを使う操作全組合せまでは実施していない。

## 制限と今後の拡張

GPU粒子シミュレーション、一括インスタンス化、軌跡履歴、Soft Particle、屈折/画面歪み、動的照明、Bloom、影/鏡像、骨追従、ノードエディターは未実装。現状は小さな発光板による層状の見え方。SSAO/SSRは既存の最終HDR近似なのでVFXにも作用する場合がある。Releaseは起動時読込みのみで監視なし。HLSL欠損時はVFXだけを無効化。設定用EmitterをオンラインStateへ自動登録していない。ゲーム側は保存済みage/固定seedで共有関数を利用する。

参考のVfxSystem/VfxPass/HLSLは寿命・固定パラメーター・板の手続き形状・合成層の設計を読むためだけに使用した。参考ルートにプロジェクト全体のLICENSEが見つからず、実装コード/第三者資産はコピーせず新規実装。第三者ライブラリのLICENSEは保持。

## 2026-11-12 差分・引継ぎ整理完了

前日の実装の再開確認を完了。共通HLSL、Emitter/System/Renderer/JSON、テスト、ガイドの両ルート同一性、プロジェクトへのソース登録、19種類の見本Sceneと19単体PrefabのJSON、前日の両ルートDebug/Release成功ログ、git diff --checkを確認した。HLSLのAPI・内容・hashは変更していない。接続漏れに関する追加修正は今回行わず、追加ビルド・GPUテストも重複して実行していない。前述のGPU/Editor結果は2026-11-11の実施結果。

今回変更は引継ぎ文書の整理のみ。UIは操作していない。未コミットの既存作業（当たり判定表示・モデル用ホットリロード等）は維持し、commit/pushなし。エンジン側VFX基盤の今回の範囲は完了。今後の機能拡張は上記の制限を出発点とする。ゲーム固有の技調整・HP・SA保証・バーンアウト・ロードアウトは2週間制作側の担当。
