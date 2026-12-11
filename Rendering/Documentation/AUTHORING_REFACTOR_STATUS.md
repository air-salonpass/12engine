# 制作ツールと構成整理の作業記録（作業中）

ユーザー依頼：PBR確認、起動レイアウト、地形制作、C++登録スクリプトをexeのオブジェクト/Playerへ装着、Collider/RigidBodyも追加、長いframework構成の解消、2週間制作への反映、Customize Fighterへの改名。参考hatakeは読取りのみ。共通機能は両エンジンへ個別反映。

## 現在の実装

- PBRは既存実装あり。ネイティブはGltfRenderer、ゲームはgltf_model_ps.hlslのCook-Torrance GGX。材質色・metallic/roughness・法線等を使用。描画を別方式へ上書きしていない。
- Rendering/Scripting/ScriptRegistry.h、BuiltinScripts.cpp、ScriptInspector.h：C++登録型からInspector一覧を作り、Entityへscript_componentを装着。「回転」「上下移動」の実例。EntityFeatures.hで保存・読込み、Registry複製/Undoが値をコピー。未登録型は実行せず値を保持。C++追加はビルドが必要、DLL動的差替えではない。
- ゲームへ汎用Collider/RigidBody/CharacterController定義とPhysicsSystemを導入。PhysicsInspector.hが追加・設定UI。格闘Playerは専用固定更新を使い、汎用RigidBodyの二重制御を避ける。既存の戦闘赤緑判定とは別のCollider枠を表示する接続を作業中。
- Terrain/TerrainDocument.h、TerrainEditor.h、TerrainCollision.h：33×33の高さ場を上面キャンバスで盛る/削る/平坦化/平滑化。1ストロークUndo/Redo、.terrain.json保存、Sceneへ高さを格納、外部素材なしのglTFメッシュを書き出して既存PBR描画器で表示。描画と三角形補間を揃えた高さサンプル/Ray、汎用落下物とCharacterControllerの中央接地。Scene View上の直接3Dブラシ、洞窟、テクスチャレイヤー、LODは未実装。
- 3Dモデルの差替えはupdateのフレーム境界で実行。描画反映済み高さ場をPhysicsへ渡し、ブラシ編集中の未反映形状を使わない。エンジンはTerrainIntegration.cpp、ゲームはApplication/Editor/TerrainIntegration.cpp。
- 新レイアウト：左Hierarchy、中央Scene/Game切替、右Inspector、下Project。旧ImGuiにDocking APIがないため自由Dockではなく初期レイアウトの変更。
- ゲームはCustomizeFighter.sln、Rendering/CustomizeFighter.vcxproj、実行名CustomizeFighter.exeへ変更。タイトル文言はCustomize Fighter。resources/TwoWeekFighterなど既存Asset互換パスは維持、フォルダーの2週間制作も維持。ツールの実行先参照を更新。
- ゲームframework.cppを入口20行程度へ縮小。ApplicationHost/Lifecycle、Rendering/PresentationServices/FrameRender、Assets/ModelCatalog、Editor/EditorWindows/ScenePersistence/SceneSelection、Combat/FighterMotionPreview、Scripts/CombatGameScriptへ分離。ゲーム全体の固定更新はapplication_script_registryで登録し呼出し、元の戦闘順序は維持する。framework.hは互換サービス宣言として残る。

## ここまでの確認

- 両エンジンの最終Debug/Releaseビルド成功、AuthoringTests両構成PASS（スクリプト登録/装着/設定保存/未登録型維持/複製、地形ブラシ/保存/メッシュ/三角形Ray、RigidBody接地）。ログBuild/20261128_editor_*.log、20261128_authoring_*.log。
- チームDebug exeで新レイアウト、回転スクリプトの追加と実回転、Terrainの起伏生成/3D表示/キャンバス/保存を目視確認。確認用exeは終了。生成地形はresources/generated（Git除外）。
- ゲームDebugは一度改名・分割後にビルド成功。その実機確認で、非表示Gameビューが幅0になりFrontendのInvisibleButtonがassertする不具合を発見し、Scene編集中はゲームメニューを描かないガードを追加して再ビルド中。FPSタイトルの旧名も修正中。

## 次に必ず行うこと

1. ゲームの現在のDebugビルドを待ち、ログのerrorと結果を確認（functionsのsession 7411が生きていればpoll）。ビルド中の既存ソースは編集しない。
2. ゲームのEditorプレビュー更新経路を修正：framework.h::runはfrontendPage!=0でupdateを呼ばないため、Scene編集中のTerrain適用・スクリプト再生が進まない。Editorの場合だけupdateを呼ぶか専用ツール更新を接続し、既存の戦闘/音を二重更新しない。変更前にバックアップ。Game表示の矩形0へのblitもguardする。
3. CombatDebugView.cppの新汎用Collider枠はWorldOverlay::boxが±0.5の箱なのでScaleを半幅の2倍にする（現在追加コードは半幅のまま）。
4. ゲームDebugの起動画面/名称/Script追加/Terrain反映を実機確認し、確認用ゲームを閉じる。
5. ゲームReleaseと最終Debug、AuthoringTests（ゲーム側も）をビルド。既存--rollback-smoke-testとTools/RunOnlineBattleTest.ps1で実ゲーム/UDP回帰を行う。改名前exeではなくCustomizeFighter.exeを使う。新規ComponentをオンラインCodecへ自動登録したわけではない点を説明する。
6. 日本語の実装案内/制限/確認結果を両エンジンとゲームへ整備し、IMPLEMENTATION_MAPへリンク。ゲームHANDOFFも追記。git diff --check、共有ファイル同一性、古い実行先参照を確認。commit/pushは行わない。

## 所有・退避

両エンジンには前タスクの未コミットVFX/判定表示/モデルホットリロードがあるので消さない。今回の退避は各ルートtmp/Modernize20261128、ゲームの元framework.cpp/h、元sln/vcxproj/filters等もここへ残した。ゲームの別チャット01a16e3b-efe3-7a72-aab0-fa6b0c5d6a36は最初の読取り確認時idle。今回は新しいメッセージを送っておらず、このチャットがユーザーの明示依頼でゲーム原本を編集している。参考元/提出用コピーは無変更。サブエージェントなし。

## 起動サイズの追加指定

起動はタスクバーを残す最大化（SW_SHOWMAXIMIZED）へ変更。両エンジンとCustomize Fighterに反映。ゲームの自動ボーダーレス起動を外し、F11による任意の切替えは維持する。自動検証のSW_HIDEは従来どおり非表示で起動する。通常ウィンドウへ戻すにはタイトルバーの元に戻すボタンを使う。Windows側のタスクバー自動非表示設定は変更しない。
