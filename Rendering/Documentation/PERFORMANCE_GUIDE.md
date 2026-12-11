# ロードとフレーム性能の確認

## 広いマップの見本

DebugのProjectから サンプル → Maps → 07_Windcut_Basin を開く
風で削れた谷と斜面に手続き地形を使い 既存の岩や柱を配置したオリジナルの見本
768 m四方 65 × 65点 8192地形三角形に 3種類のモデルを72個配置
読み込み後はTerrainの専用ウィンドウで高さを調整できる
地形セルは12 mなので 細かい段差は配置モデルで補う
現在は単一の高さ場で 地形チャンクや遠景のLODを含まない

## 計測

プロジェクトのルートで以下を実行する
Releaseの値は非表示ウィンドウでの平均フレーム処理速度
画面に表示できるFPSとは別で 比較するときは同じPC 同じScene 同じ条件を使う
初回のディスクキャッシュやGPUドライバーのキャッシュでも数値は変わる

```powershell
./Tools/MeasureEngineLoad.ps1
./Tools/MeasureEngineLoad.ps1 -Configuration Debug -GpuValidation
./Tools/MeasureEngineLoad.ps1 -Scene ""
```

引数を省くと広い谷の見本を使う 空のScene引数で標準起動を計測する
Rendering/load-profile.tsv に初期化 最初のフレーム 素材ごとの処理時間 素材が揃ったフレーム 120フレームの平均を記録する
ワーカー時間にはファイル読み込み CPU展開 Copy Queueのフェンス待ちを含む
並列に走るので各素材の時間を足しても画面上の待ち時間にはならない
GPU検証はDebugで利用可能なD3D12 Debug Layerのエラーを数える

## 機能を入れる位置

| やりたいこと | 入れる位置 | 理由 |
| --- | --- | --- |
| ファイル読み込みと展開 | ModelResourceManager.cpp のワーカー | マウス入力と描画を止めない |
| 頂点や画像のGPU転送 | GltfModel.cpp の Copy Queue | 描画命令とアップロードを別キューで進める |
| 読み込んだ物を使い始める | NativePreview.cpp のフレーム境界 | 描画中にSceneやDescriptorの参照先を入れ替えない |
| 当たり判定やゲーム処理 | SystemsとComponent | Rendererへゲーム判断を混ぜず 必要なEntityだけを見る |
| 保存やUndo | 編集が確定した操作 | 毎フレームのJSON保存やScene全体のコピーを避ける |
| 描画用の変換や生成 | 更新されたデータだけを描画側で反映 | 変更がない地形やUIを毎フレーム作り直さない |

通常起動はインデックス付き頂点描画を使う 保存済みSceneのMesh Shader設定がオンでも同じ
PERF_MESH_SHADER 検証で使う場合は起動前に JISAKU_EXPERIMENTAL_MESH_SHADER=1 を設定する
対応GPUとビルド済みの同じHLSLが揃うときだけ Mesh Shaderの設定が表示される
SKINNED_DRAW_PATH 関節で変形するモデルは設定に関係なく通常のインデックス付き頂点描画を使う
起動時のCesiumManを再生し Scene ViewとGame Viewの両方で形が崩れないことを確認する
モデル用HLSLを書き換えてHot Reloadしたときは通常の頂点描画へ切り替わる
Mesh Shaderでも確認する場合はx64を再ビルドする

主要な実装では原因と責務が検索できる名前をコメントに入れる
PERF_COPY_QUEUE GPU転送と待ち合わせ
PERF_ASSET_WORKERS 非同期ロードと上限
PERF_MESHLET_BUILD Meshlet作成のCPU処理
PERF_MESH_SHADER 描画の切替え
PERF_SHADER_STARTUP 起動時のPSO構築
PERF_EDITOR_UNDO Undoの保存時期
PERF_LOAD_PROFILE 計測の入口

## チーム作業と次のチャットへの引き継ぎ

制作開始後はステージングやpullの前にfetchして upstream と現在の差分を確認する
他の人の変更をpullしたら 取り込まれたコミットのロード 描画 毎フレームの更新を確認する
重そうな箇所はファイルと関数 どの操作で負荷が出るか 計測方法 修正案を報告する
実測した問題とコードからの推測は分ける
新しいチャットへ移るときはこのガイドとAGENTS.mdを最初に読む場所として引き継ぐ
今の対象はチーム用と個人用のエンジン

## 2026年12月11日の計測結果

RTX 4050 Laptop GPU Core i7-13620H 同じPCでの計測
実ウィンドウのクライアント領域は1920 × 1009
地形と初期モデルが揃った後 30フレーム待ってから120フレームを測った

| 構成 | 最初のフレーム | 地形と素材が揃うまで | 平均FPS | フレーム時間の95パーセンタイル |
| --- | ---: | ---: | ---: | ---: |
| Release 実ウィンドウ | 1.34秒 | 1.37秒 | 144.2 | 9.27 ms |
| Debug 実ウィンドウ | 1.20秒 | 1.34秒 | 107.6 | 6.35 ms |

実ウィンドウ条件は -Visible を指定する
Releaseはディスプレイの更新周期に近い値で GPU単体の上限を示す値ではない
別途 DebugのD3D12 GPU検証でエラー0
この結果は静的な広域サンプルを使った単発計測
ゲーム中の敵やNPCの更新 大量の植生 エリアを移動したときの追加ロードは含まない

Releaseの初期化は約1.25秒で 素材が揃うまでの時間の大半を占める
次に調べる場所は起動時の他の描画パスのShaderコンパイルとPSO構築
地形を頻繁に編集する用途では TerrainIntegration.cpp の書き出しとモデル差し替えを分けて計測する
同じ条件の旧版との比較値は未取得
