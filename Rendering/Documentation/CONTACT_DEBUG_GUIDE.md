# コリジョン表示と格闘の当たり判定確認

## エンジンの通常表示

Scene View上部の「Scene View」→「Debug Lines」で表示を切り替えます。同じメニューで「コリジョン（物理Collider）」「格闘判定（攻撃：赤 / やられ：緑）」「両方を表示」を選べます。
通常表示はPhysicsSystemが使うAxis Aligned境界の12本の辺です。Sphere/Capsuleも現在の物理実装で使う外接境界であり、見た目の球や骨形状を推測して描きません。
格闘判定は接触Systemから渡されたデータだけを描きます。提供がないSceneでは「格闘判定の提供なし」と表示し、キャラクターモデルから箱を自動生成しません。
既存サンプルの06_Ruins_Courtyard.jsceneなどで通常Collider表示を確認できます。格闘用の実接続サンプルは2週間制作です。

## 2週間制作での身体と攻撃判定

2026-10-29 ゲーム側で頭 胴 腕 脚の34領域と拳 足 必殺技の骨追従実判定を導入しました
通常技と近接必殺は矩形同士 弾は身体への円スイープで接触を検査します
緑は身体 赤は攻撃の実領域です 従来の中心点と円の表示段階は終了しました
F8またはポーズ/通信メニューで表示し --contact-previewで静止姿勢の確認もできます
ゲーム原本の Rendering/Documentation/CONTACT_DEBUG_GUIDE.md に定義 呼出し順 保存境界と試験をまとめています

骨名や格闘の技データはゲーム固有です このエンジンのSceneへ自動でhurtboxを追加する機能ではありません
共通のWorldOverlay ContactDebugFrame ContactGeometryは変更していません
エンジンの通常Colliderと格闘表示モードは上記の提供口を継続して使用します

## 別ゲームへ接続する場合

接触Systemで実際に使った形状を native_preview12::contact_debug() へ渡します
固定更新の先頭でclearし hurt attack throw_range pushと役割を付けてaddします
矩形 円 線 点を最大256件保持し 攻撃は赤 やられは緑の半透明で描きます
更新と接触の正本はCPU側に置き 描画時だけの骨行列を戦闘へ逆流させないでください

表示設定と形状スナップショットは診断専用で Component Scene/Prefab 複製 Undo 通信チェックサムには含めません
身体幅などを保存編集する機能が必要なら別のゲームデータとして定義し 検証 保存 同期へ接続します
Inspectorで身体判定を編集する機能はまだ提供していません

## 確認方法

Tools/ContactDebugTestsはDebug/Releaseで投影 半透明 カテゴリ 件数上限と従来の共通スイープを検査します
実ゲームの身体接触は2週間制作のBodyGeometryTestsと--rollback-smoke-testで別途検証します
エンジン単体のビルド成功と ゲームの身体接触やLAN対戦の検証結果は区別します