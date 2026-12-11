# 2D UIの作成と描画順

Debugで `2D UIを作成` を押すと 四角いUIがHierarchyへ加わる
Scene ViewでクリックするとInspectorが切り替わる
UIをドラッグすると位置が変わる
Inspectorで幅と高さ 色 文字 表示の有無 クリック判定の有無を調整できる

Hierarchyの行を別の行の上半分へ落とすとその前 下半分ならその後ろへ移動する
2D UIはHierarchyの上から下へ描くので 下にあるUIが手前に出る
ゲーム中のクリックは表示中かつ判定が有効なUIのうち 一番手前のものだけに届く
Scene Viewでは緑枠でクリック範囲を表示し 選択中のUIは黄色枠で表示する
判定を切ったUIもSceneではクリックで選択できる

## 見本を試す

エンジンはProjectのサンプルから `Canvas` を開き `Canvas_Overlap.jscene` をダブルクリックする
Customize Fighterでは `Open Scene` で `Rendering/resources/samples/Canvas/Canvas_Overlap.jscene` を選ぶ
エンジンのGame Viewで青と橙が重なる場所をクリックすると 橙のクリック回数だけが増える
青の行を橙より下に移してもう一度クリックすると 青が手前に出て青の回数が増える
判定のチェックを外すと 背後に判定がある場合はそちらに届く
Customize Fighterではメニューを閉じたゲーム画面でUIの入力を処理する
オンライン対戦中はこのUIへの入力と編集を止める

エンジンのReleaseを直接確認するときは Renderingを作業フォルダーにして exeの引数に `resources/samples/Canvas/Canvas_Overlap.jscene` を渡す
ReleaseはHierarchyやInspectorを開かず Canvasを画面へ重ねる
2画面では縦横比を保ったままパネル全体を覆うため 元映像の上下または左右が切れる
3Dの選択とGizmoには同じ切り取り範囲を適用する
UIは各パネル内の比率で配置するため 3D映像の切り取りには追従しない

## 実装を読む順番

`Components/CanvasWidgetComponent.h` は位置 幅 高さ 色 文字 判定設定を保持する
位置と大きさはパネル内の0から1の値で 左上が原点
`Editor/CanvasEditor.h` は描画順に四角を描き マウス位置を調べて最前面の判定を選ぶ
描画順は `hierarchy_order_component` で保持し Entityの物理更新順は維持する
エンジンは `DirectX12/NativePreview.cpp` から呼ぶ
Customize Fighterは `Application/Editor/EditorWindows.cpp` と `Application/Rendering/FrameRender.cpp` から呼ぶ

ゲーム側でクリックによる機能を作る場合は `Scripting/BuiltinScripts.cpp` の `engine.ui_counter` を参照する
UIのEntityにScriptを付け `canvas_widget_component::pressed` を更新時に読んで処理する
クリック値は描画時に入る一時値なので SceneやPrefabへ保存しない
`Scripting/EntityFeatures.h` が表示設定と順序をSceneへ保存する
エンジンではPrefab保存と複製にも対応し 並べ替えや移動はUndoで戻せる
Customize FighterはScene保存と複製に対応する

今回の2D共通対応は画面座標のUI 配置 選択 移動 サイズ変更 表示順 クリック判定 保存
画像Spriteの取り込み 回転した形の当たり判定 2D物理やTilemapは別の機能になる

Customize Fighterの既存のタイトル画面と対戦HUDは専用の描画処理を使う
Hierarchyで順番を変えられるのは CanvasWidgetとして追加したUI同士
