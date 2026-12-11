# シェーダーのホットリロード

## 使い方

Debug Editorを作業ディレクトリ `Rendering` で起動し、`Shaders/HotReload/Model.hlsl` を編集・保存します。自動反映は既定で有効です。約0.5秒ごとに内容を調べ、同じ内容を2回観測した後、次の描画前に反映します。保存後およそ0.5～1秒とコンパイル時間がかかります。

上部の「表示・詳細」に「シェーダーを保存時に自動反映」と「モデル用シェーダーを再読込み」があります。後者は保存直後に手動で試す操作です。同じメニューに反映結果・コンパイルエラーを表示します。エラーを修正して再保存すると再試行します。失敗のたびに自動で同じソースをコンパイルし続けることはありません。

たとえば `PSMain` の `o.color=float4(color,base.a)` の直前に `color *= float3(1,0.5,0.5);` を一時追加すると、モデルの色が変わります。確認後はその行を削除して保存してください。既存モデルの配置・選択・アニメーション時刻は維持します。

## 対象と制約

今回の対象はモデルの通常描画・反射・影用HLSLです。床、SSR、UI、Texture画像、モデルファイル、C++は対象外です。`LightingShader.h` を編集しても実行中には反映されません。外部HLSLには照明関数も含めてあり、その編集はモデル側へ反映します。床側の共通照明を変更する場合は引き続きC++ビルドが必要です。

既存のregister、定数Buffer配置、頂点入力、描画先の形式を維持し、色や照明計算を調整してください。Root SignatureやComponentの構造変更にはビルドが必要です。`#include` の読込みは未対応で、このHLSL一つで完結させます。Mesh Shaderの頂点処理は既存の `GltfMeshMS.cso` を使い、`VSMain` の変更対象は通常頂点経路だけです。Pixel ShaderはMesh Shader経路にも反映します。

反映時はメインスレッドでコンパイル・PSO生成・GPU完了待ちを行うため、一瞬止まる場合があります。無停止のバックグラウンドコンパイルは未対応です。Releaseは実行中の監視を行いませんが、起動時に同じ外部HLSLを読み込みます。外部ファイルが無い、または無効なら内蔵版で起動します。外部HLSLを配布する場合も実行時の作業ディレクトリに合わせて同じ配置を保ってください。

## 実装を読む順番

1. `DirectX12/NativePreview.cpp` の `update_shader_reload` が `update` の先頭で監視します。保存途中の内容を避けるため、安定した内容だけを渡します。GPU完了を待ってから差し替えます。
2. `DirectX12/GltfRenderer.cpp` の `reload_shader` が一時的な描画器へ候補PSOを作ります。通常・両面・半透明・影の必須PSOがすべて成功した場合だけ、Root SignatureとPSOをまとめて交換します。任意のMesh Shader経路は非対応・生成失敗時に通常経路へ戻ります。
3. `create_pipelines` と `compile_shader` がHLSLの入口をコンパイルし、失敗時のメッセージを返します。候補側にはUpload Bufferや代替Textureを作らず、元の描画資源を維持します。
4. `NativePreview.h` の監視状態はEditor専用です。Component・System追加やInspector項目はなく、Scene/Prefab保存・読込み・複製・Undo・オンライン同期には参加しません。HLSLの編集はテキストエディターとGitで管理します。

## 確認手順

両エンジンの `JisakuEngine.sln` をx64 Debug/Releaseでビルドします。実GPUでの正常ソース受入れ・構文エラー拒否・診断文取得・修正後の繰返し生成は `Tools/ShaderReloadTests/ShaderReloadTests.vcxproj` を両構成でビルドし、作業ディレクトリ `Rendering` から `../Build/ShaderReload/Debug/ShaderReloadTests.exe` またはRelease版を実行します。

Editorの目視確認では、モデルを配置して前述の色変更を保存し、次に構文エラーを一時追加して最後の正常な表示が続くこと、修正で復帰することを確認してください。自動反映OFF、手動再読込み、Play/Pause、モデル複製・Undo、Scene再読込み・Prefab配置で従来の編集操作が使えることも確認対象です。GPU生成テストは画面上の自動反映を目視確認する代わりにはなりません。
