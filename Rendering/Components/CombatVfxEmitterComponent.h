#pragma once

// Transformと組み合わせて、モデルを持たない小さな発光板を配置する。
// 設定値はScene/Prefabへ保存する。age/playingは再生状態で、読込み時は先頭へ戻る。
// GPUポインター・描画乱数を持たないので、Registryの複製とUndoで安全にコピーできる。
struct combat_vfx_emitter_component
{
    int kind = 5;
    bool enabled = true;
    bool loop = true;
    bool billboard = true;
    float lifetime = 0.65f;
    float speed = 1.0f;
    float size[2]{1.0f, 1.0f}; // 板の全幅・全高（m）。TransformのScaleも掛かる。
    float tint[3]{1.0f, 0.48f, 0.08f};
    float intensity = 1.0f;
    float rotation_degrees = 0.0f; // 板の面内で回す。飛ぶ向きや火花の向きに使う。
    int seed = 17; // 固定の模様番号。毎フレーム変更しない。
    float age = 0.0f;
    bool playing = true;
};
