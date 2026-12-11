#pragma once
#include "EntityFeatures.h"
#include "../imgui/imgui.h"
template<class Scene,class Entity,class BeforeEdit> void draw_physics_inspector(Scene& scene,Entity id,BeforeEdit before)
{
    if(!scene.transform(id)) return;
    if(ImGui::BeginCombo(u8"物理機能を追加",u8"Collider / RigidBody")) {
        if(!scene.template get<collider_component>(id) && ImGui::Selectable(u8"Collider（衝突の形）")) {before();scene.template add<collider_component>(id);}
        if(!scene.template get<rigid_body_component>(id) && ImGui::Selectable(u8"RigidBody（重さ・重力）")) {before();scene.template add<rigid_body_component>(id);}
        ImGui::EndCombo();
    }
    if(auto* c=scene.template get<collider_component>(id)) {
        if(ImGui::TreeNode("Collider")) {
            int shape=int(c->shape);const char* shapes[]={u8"箱",u8"球",u8"カプセル"};
            if(ImGui::Combo(u8"形状",&shape,shapes,3)){before();c->shape=collider_shape(shape);}
            ImGui::DragFloat3(u8"中心",c->center,.01f);if(ImGui::IsItemActivated())before();
            ImGui::DragFloat3(u8"半分の幅",c->half_extents,.01f,.001f,100);if(ImGui::IsItemActivated())before();
            ImGui::DragFloat(u8"半径",&c->radius,.01f,.001f,100);if(ImGui::IsItemActivated())before();
            ImGui::DragFloat(u8"高さ",&c->height,.01f,.001f,100);if(ImGui::IsItemActivated())before();
            if(ImGui::Checkbox(u8"押し戻さないTrigger",&c->trigger))before();
            ImGui::TreePop();
        }
    }
    if(auto* c=scene.template get<rigid_body_component>(id)) {
        if(ImGui::TreeNode("RigidBody")) {
            int type=int(c->type);const char* types[]={u8"動かない",u8"スクリプトで動かす",u8"重力で動く"};
            if(ImGui::Combo(u8"動作",&type,types,3)){before();c->type=rigid_body_type(type);}
            ImGui::DragFloat(u8"重さ",&c->mass,.05f,.001f,10000);if(ImGui::IsItemActivated())before();
            ImGui::DragFloat(u8"重力倍率",&c->gravity_scale,.01f,-10,10);if(ImGui::IsItemActivated())before();
            ImGui::DragFloat(u8"反発",&c->restitution,.01f,0,1);if(ImGui::IsItemActivated())before();
            ImGui::TreePop();
        }
    }
}
