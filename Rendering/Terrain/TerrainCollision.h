#pragma once
#include "TerrainDocument.h"
#include "../Components/ColliderComponent.h"
#include "../Components/RigidBodyComponent.h"
#include "../Components/CharacterControllerComponent.h"
#include "../Components/TransformComponent.h"

// 高さ場を足元の支持面として扱う。箱・球・カプセルの中央接地用で、洞窟や側面の壁Solverではない。
// 描画へ反映済みのdocumentだけを渡す。編集中の未反映の高さを物理へ渡さない。
template<class Scene> void resolve_terrain_support(Scene& scene,const terrain_document* terrain)
{
    if(!terrain || !terrain->enabled) return;
    scene.template for_each<transform_component,collider_component>([&](auto id,auto& tr,auto& collider){
        auto* body=scene.template get<rigid_body_component>(id);
        auto* controller=scene.template get<character_controller_component>(id);
        if(collider.shape == collider_shape::mesh || !collider.enabled || collider.trigger || !(collider.collision_mask&1u))return;
        if(!(controller&&controller->enabled) && !(body&&body->enabled&&body->type==rigid_body_type::dynamic_body))return;
        float y=0;if(!terrain->sample(tr.position[0]+collider.center[0]*tr.scale3[0],tr.position[2]+collider.center[2]*tr.scale3[2],y))return;
        const float half=collider.shape==collider_shape::sphere?collider.radius:collider.shape==collider_shape::capsule?collider.height*.5f:collider.half_extents[1];
        const float bottom=tr.position[1]+collider.center[1]*tr.scale3[1]-half*std::abs(tr.scale3[1]);
        const float velocity=controller&&controller->enabled?controller->vertical_velocity:body->velocity[1];
        if(bottom<=y+.01f && velocity<=0){tr.position[1]+=y-bottom;if(controller){controller->grounded=true;controller->vertical_velocity=0;}if(body)body->velocity[1]=0;}
    });
}
