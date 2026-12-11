# 画像を使わない戦闘VFX

## 見本から始める

Debug Editorの「表示・詳細 → 戦闘VFXの見本を開く」で、19種類を並べたSceneを開きます。現在の編集を残すなら先に保存してください。ProjectのSamplesから `CombatVfx/CombatVfx_Gallery.jscene` を開く方法もあります。切替えはUndoで戻せます。見本はこの機能のコードと設定だけで作っており、外部の画像・モデルは不要です。

Hierarchyで `01_RisingFlame`、`14_VioletBolt`、`18_ProjectileTail` などを選ぶと、Inspectorの「戦闘VFX」で種類、発光色、幅・高さ、強度、寿命、再生倍率、角度、固定の模様番号を調整できます。`F`または「編集 → 選択物へカメラを寄せる」で拡大できます。見本の全景は比較用に小さめです。位置はTransformまたはGizmoで変更します。

「表示・詳細 → 戦闘VFXを追加（画像不要）」はモデルを持たないEntityを作ります。既存モデルを選びInspectorで「戦闘VFXを追加」も可能ですが、現在は骨追従ではなくEntityの原点へ付きます。手や足に付けるにはゲーム側で別EntityのTransformを更新してください。

## 再生・保存の操作

- Play中は他のSystemと同じ時間で進み、通常のPauseで止まります。「表示・詳細 → Pause中もVFXだけプレビュー」をONにすると、ゲームを止めたままVFXだけを動かせます。一人称プレイ中のEscポーズにはこの例外を適用しません。
- Inspectorの「先頭から再生」でageを0に戻し、「再生」をOFFにするとその時刻で止められます。「時刻（確認用）」を動かすと再生を止めて形状を確認できます。寿命末尾では完全に消えます。「繰り返す」をOFFにすると一度で終了します。
- 幅・高さは板の全幅・全高（m）です。TransformのXY Scaleも掛かります。キャラクター全体の大きさをそのまま使うと画面を覆うので、手や命中点の大きさに調整してください。画像なしでも発光範囲は自分で決める必要があります。
- 「カメラを向く」がONならカメラの右・上を使う板で描きます。TransformのZ回転と面内の角度で回転します。OFFならTransformのXYZ回転で向きを決められ、床の輪にも使えます。TransformのZ Scaleは板の厚さを持たないため使いません。
- Ctrl+D／「編集 → 選択物を複製」、Gizmo、Delete、Undo／Redoに対応します。画面上の直接選択は既存ColliderのRaycastを使うため、Colliderを持たないVFX単体はHierarchyで選択してください。
- Scene保存と単体Prefab保存の両方へ設定を残します。再生中のage/playingは設定ファイルに書かず、読込み後は先頭から再生します。複製・UndoのSnapshotにはその時点の再生状態もコピーされます。Undo対象とファイル保存対象は同一ではありません。
- `resources/samples/CombatVfx` には19個の単体Prefabがあります。Projectからダブルクリックで追加、またはSceneへのドロップで位置を指定できます。VFXのPrefabはモデルを持たないため、モデル用ドラッグ仮表示はありません。ドロップ確定後に表示されます。

## シェーダーを変える

`Effects/ProceduralCombatVfx.hlsli` を編集・保存すると、Debug Editorは約0.5秒ごとに確認し、同じ内容を2回観測してから反映します。保存後およそ0.5～1秒とコンパイル時間がかかります。「表示・詳細 → VFXシェーダーを再読込み」で手動実行もできます。「VFXシェーダーを自動反映」をOFFにすると監視を止めます。

反映時はGPU完了を待ち、候補のPSOが成功した場合だけ交換します。構文エラーやPSO生成失敗時は直前の描画を維持し、同じメニューにエラーを表示します。失敗した同じ内容を毎フレーム再試行しません。修正して保存するか手動再読込みで再試行します。コンパイルはメインスレッドなので反映時は短く停止します。

Releaseは起動時の読込みだけで、実行中は監視しません。実行時の作業ディレクトリは `Rendering`、ファイルはその直下の `Effects/ProceduralCombatVfx.hlsli` です。配布時もこの配置を保ちます。HLSLが欠けた場合はエンジンを起動しつつVFX描画だけを無効にします。Debugならメニューで原因を確認し、ファイルを戻して再読込みできます。

既存のモデル用 `Shaders/HotReload/Model.hlsl` とは別の読込み口です。共有HLSLは関数だけの契約を保ち、Textureやregisterを追加しないでください。kind18はUV上で右へ進む核と左の尾です。左右反転は呼出し側のUV・板の向きで行います。

## C++から使う手順と読む順番

1. `Components/CombatVfxEmitterComponent.h` が設定と再生状態です。Entityへ `transform_component` と `combat_vfx_emitter_component` を付けます。Model Rendererは不要です。kindは0..18、seedは0..65535の固定値、tintは呼出し元の指定色です。番号で色を強制変更しません。
2. `Systems/CombatVfxSystem.h` の `update(scene, delta)` を、ゲームの確定した時間で一度だけ呼びます。`advance` は単発終了とループの余り時間を扱い、不正な数値を `sanitize` で範囲内へ戻します。NativePreviewは `update` でAnimationの直前に呼びます。描画側でageを増やすとScene/Gameビューで倍速になるため禁止です。
3. `DirectX12/CombatVfxRenderer.cpp` が、共有HLSLへ定数を渡して6頂点の板を描きます。NativePreviewの `render_scene_image` がモデルの後、HDR色だけへ加算します。深度は読むだけ、法線・深度・影は書きません。空の手前にも発光が残るよう、SceneのHDR背景は0でクリアし、ScreenSpaceReflectionの背景合成でHDR加算色を手続きの空へ加えます。
4. Rendererを他へ組み込むときは `initialize(device)`、GPUフレーム開始時に一度だけ `begin_frame(frame_index)`、色RTV1枚（R16G16B16A16_FLOAT）とDSV（D32_FLOAT）をbindして `render` の順です。Upload領域はフレーム別で1024描画まで。超過は破棄され `dropped()` で数えます。Sceneを描き直す場合も同フレームでは `begin_frame` をやり直さず、使用中の定数領域を上書きしないでください。
5. `NativePreview.cpp` のInspectorは編集前Snapshotを既存のUndoへ積みます。`save_scene/load_scene` と `save_prefab/load_prefab` が `Effects/CombatVfxSerialization.h` を共通に使い、`combat_vfx` キーへ設定を保存します。古いファイルにこのキーがなければVFXを追加しません。
6. 別ゲームの描画器では `EvaluateCombatVfx(uv, progress, kind, seed, tint)` だけを利用できます。UV0..1、progress=保存済みage/lifetime。返り値は非プリマルチHDR RGBとalphaで、加算合成はSrcAlpha/Oneを使います。One/OneならRGBへalphaを一度だけ掛けます。Pixel Shader専用で輪郭AAにfwidthを使います。

このEmitterはEditor用の独立した再生部品であり、オンラインのState保存へ自動登録されません。巻き戻し中のゲームではイベントID・age・seedをゲーム側のStateへ持ち、描画時の乱数や実時刻を使わずに呼び出してください。GPU間で完全一致する画素は保証しません。VFX画像を戦闘の命中判定に使わないでください。

## 今回の範囲と制限

白芯、固定seedの火花、膨張リング、ノイズ消失、炎・電撃リボン、溜め、風圧、接近残光、波動の核と尾を描きます。色・形・寿命の編集、保存、単体Prefab、プレビュー、共有HLSLの再読込みまで実装済みです。

GPU粒子シミュレーション、描画の一括インスタンス化、軌跡の履歴蓄積、深度からのSoft Particle、屈折・歪み、動的な周囲照明、Bloom、影・平面鏡像、骨追従、ノード式VFXエディターは未実装です。SSAO/SSRは最終HDR色へ作用する既存の近似なので、VFXも影響を受ける場合があります。発光の加算だけでは実際の床や人物を照らしません。

## 確認

両ルートの `JisakuEngine.sln` をx64 Debug/Releaseでビルドします。`Tools/CombatVfxTests/CombatVfxTests.vcxproj` も両構成でビルドし、作業ディレクトリRenderingから `../Build/CombatVfx/Debug/CombatVfxTests.exe` またはRelease版を実行します。

テストは設定JSON往復（ageリセット）、Registry複製とSnapshot独立性、Pause/単発/ループ、数値補正、Workerの起動直後投入64回、実D3D12上の19種類×4時刻、有限なHDR、局所的な発光、深度遮蔽、寿命末尾、同入力の画素再現、構文エラー後も同じ画素を保持すること、正常再読込み復帰、1024描画上限、D3D12 Error/Corruption無しを確認します。画素の一覧はBuild/CombatVfx/Atlas.ppmへ出力します。

チーム側Debug Editorで、見本のScene/Game表示、Inspectorの幅変更、Undo/Redo、単体Prefab保存・再配置、20個を含むScene保存・再読込みを確認済みです。検証用の保存先はtmp/CombatVfx_20261111です。個人側の目視操作は重複して実施せず、同じ実装のビルドとGPUテストで確認します。
