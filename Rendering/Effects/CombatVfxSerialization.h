#pragma once
#include "../Systems/CombatVfxSystem.h"
#include "../tinygltf-release/json.hpp"

// Sceneと単体Prefabで同じキー・既定値を使う。読込み時のageは0、playingはtrueへ戻す。
// 実行中のState保存・オンライン同期にはこの設定用JSONを流用しないこと。
inline nlohmann::json save_combat_vfx(const combat_vfx_emitter_component& source)
{
    auto e=source;
    combat_vfx_system::sanitize(e);
    return {{"kind",e.kind},{"enabled",e.enabled},{"loop",e.loop},{"billboard",e.billboard},
        {"lifetime",e.lifetime},{"speed",e.speed},{"size",{e.size[0],e.size[1]}},
        {"tint",{e.tint[0],e.tint[1],e.tint[2]}},{"intensity",e.intensity},
        {"rotation",e.rotation_degrees},{"seed",e.seed}};
}
inline combat_vfx_emitter_component load_combat_vfx(const nlohmann::json& j)
{
    combat_vfx_emitter_component e;
    e.kind=j.value("kind",e.kind); e.enabled=j.value("enabled",e.enabled);
    e.loop=j.value("loop",e.loop); e.billboard=j.value("billboard",e.billboard);
    e.lifetime=j.value("lifetime",e.lifetime); e.speed=j.value("speed",e.speed);
    e.intensity=j.value("intensity",e.intensity); e.rotation_degrees=j.value("rotation",e.rotation_degrees);
    e.seed=j.value("seed",e.seed);
    if (j.contains("size") && j["size"].is_array())
        for (size_t i=0;i<2 && i<j["size"].size();++i) e.size[i]=j["size"][i].get<float>();
    if (j.contains("tint") && j["tint"].is_array())
        for (size_t i=0;i<3 && i<j["tint"].size();++i) e.tint[i]=j["tint"][i].get<float>();
    combat_vfx_system::sanitize(e);
    return e;
}
