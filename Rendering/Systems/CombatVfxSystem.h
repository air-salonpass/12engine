#pragma once
#include "../Scene/SceneRegistry.h"
#include "../Components/CombatVfxEmitterComponent.h"
#include <cmath>

// Editorとゲームから渡された時間だけを進める。renderから呼ぶとビュー数倍速になるので禁止。
class combat_vfx_system
{
public:
    static void sanitize(combat_vfx_emitter_component& e)
    {
        auto finite = [](float x, float fallback) { return std::isfinite(x) ? x : fallback; };
        e.kind = (std::clamp)(e.kind, 0, 18);
        e.lifetime = (std::clamp)(finite(e.lifetime,0.65f),0.02f,60.0f);
        e.speed = (std::clamp)(finite(e.speed,1.0f),0.0f,8.0f);
        for (float& x:e.size) x=(std::clamp)(finite(x,1.0f),0.01f,20.0f);
        for (float& x:e.tint) x=(std::clamp)(finite(x,0.0f),0.0f,4.0f);
        e.intensity=(std::clamp)(finite(e.intensity,1.0f),0.0f,8.0f);
        e.rotation_degrees=std::fmod(finite(e.rotation_degrees,0.0f),360.0f);
        e.seed=(std::clamp)(e.seed,0,65535);
        e.age=(std::clamp)(finite(e.age,0.0f),0.0f,e.lifetime);
    }
    static void advance(combat_vfx_emitter_component& e, float delta)
    {
        sanitize(e);
        if (!e.enabled || !e.playing || !std::isfinite(delta) || delta<=0) return;
        const double age=double(e.age)+double(delta)*e.speed;
        if (e.loop) e.age=static_cast<float>(std::fmod(age,double(e.lifetime)));
        else {
            e.age=static_cast<float>((std::min)(age,double(e.lifetime)));
            if (e.age>=e.lifetime) e.playing=false;
        }
    }
    void update(scene_registry& scene, float delta) const
    {
        scene.for_each<combat_vfx_emitter_component>([&](scene_entity, auto& e) { advance(e,delta); });
    }
};
