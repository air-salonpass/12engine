# Editorの操作とファイル整理

## Scene ViewとGame View

Scene Viewは配置と選択を行う編集画面
Game ViewはGizmoを重ねずに映像を確認する画面
上部のタブをクリックして切り替える
タブをドラッグするとパネルを移動できる
分割ガイドへドロップすると左右や上下に分割できる
上部の `2画面` でもScene ViewとGame Viewを左右に並べられる
`配置を戻す` で初期のタブ配置へ戻す
配置はRenderingを作業フォルダーにしたとき `editor-layout.ini` に自動保存される
OSの別ウィンドウへの切り離しは有効にしていない
Customize Fighterは現在 同じ完成映像を両ビューへ転送する構成
独立した2台のCameraで別々に描画する機能とは区別する

## Projectで使うものを探す

エンジンでは `.glb` `.gltf` `.jprefab` `.jscene` を表示する
モデルはSceneへドラッグして配置する
PrefabとSceneはダブルクリックで読み込む
Customize Fighterでは現在ドラッグで配置できる `.glb` `.gltf` を表示する
対応するファイルが下にないフォルダーも隠す
C++ Shader 画像 単体のbinなどをモデルと同じ一覧に混ぜない
新しいファイルを外部で追加したら `更新` を押す
フォルダーの検索は背景で進むため 読込み直後は一覧が一時的に空になることがある
プロジェクト管理用の .git .vs Build tmp x64 とシンボリックリンクは検索しない
巨大なフォルダーでは子孫20000項目までを調べるため 見つからなければ目的のAssetフォルダーへ直接移動する

## Sceneで選択して編集する

配置モードをOFFにして 見えているモデルを左クリックする
Hierarchyの選択とInspectorが切り替わる
Colliderを付けていない装飾モデルも選択できる
モデルの骨とNodeの変形を評価した境界で選ぶため 細かい三角形単位の選択ではない
重なっているモデルではRayの入口が近いものを選ぶ
空白のクリックでは現在の選択を維持する
Gizmoの矢印で移動 円で回転 軸の四角で拡縮する
操作モードは上部の移動 回転 拡縮から選ぶ
エンジンはGizmoの操作開始時にUndo用の状態を保存する
Customize Fighter側のUndoは別実装であり この変更ではエンジンと同じUndo履歴を移植していない
オンライン対戦中はCustomize Fighter側のSceneクリック編集を無効にする

## 実装を読む順番

1 `Editor/DockLayout.h` で初期配置と2画面配置を確認する
2 `Editor/AssetBrowser.h` で対応拡張子と背景検索を確認する
3 `Editor/ModelSelectionBounds.h` で骨の姿勢を含む選択用の境界を確認する
4 `Editor/ScenePicking.h` でWorldのRayをLocalへ戻す処理を確認する
5 エンジンは `DirectX12/NativePreview.cpp` のrenderでUIと選択を呼ぶ
6 Customize Fighterは `Application/Editor/EditorWindows.cpp` でUIを作り `Application/Rendering/FrameRender.cpp` で選択とGizmoを処理する

配置設定はSceneやPrefabの中身とは独立している
UIを移動してもObjectのTransformやComponentは変わらない
クリック選択だけではObjectを複製しない
モデル配置は既存のAsset読込みとEntity生成を経由する
モデル内の選択用データは実行時キャッシュであり SceneやPrefabへ保存しない

## Visual Studioのフィルター

新しいcppは用途に対応した実フォルダーへ置き vcxprojに登録する
新しいHeaderや説明も同じタイミングで登録する
その後プロジェクトのルートで次を実行する

```text
./Tools/SyncProjectFilters.ps1
./Tools/SyncProjectFilters.ps1 -Check
```

通常実行はRenderingとToolsのvcxprojを読み 実フォルダーに合わせてfiltersを生成する
Application Editor Scripting Terrain Documentation ThirdPartyなどから機能を探せる
ルート直下のコードもApplicationへまとめる
Editor Scripting Terrain DocumentationなどのHeaderと説明ファイルは不足分を登録する
cppはコンパイル対象を勝手に変えないため自動追加しない
既存のビルド条件や追加ライブラリ設定は維持する
-Checkはファイルを書き換えず フィルター未登録を見つけると終了コード1を返す
旧DX11保守用プロジェクトもフィルター整理の対象に含む

## 確認手順

Debugで起動してSceneとGameの切替え 移動 2画面 配置を戻すを順に試す
ProjectでモデルとPrefabやSceneだけが見えることを確認する
同じモデルを複数置いて 各ObjectをSceneとHierarchyの両方から選択する
Gizmoで位置と回転を変え エンジンではUndoとRedoを試す
Sceneを保存して開き直し TransformとComponentが復元されることを確認する
Releaseもビルドして起動を確認する
Customize FighterのEditorはUSE_IMGUIを有効にしたDebugに表示される
Releaseのゲーム操作画面をEditorへ置き換えない
