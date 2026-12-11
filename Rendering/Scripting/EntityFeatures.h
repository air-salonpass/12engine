#pragma once
#include "ScriptRegistry.h"
#include "../Components/CanvasWidgetComponent.h"
#include "../Components/ColliderComponent.h"
#include "../Components/RigidBodyComponent.h"
#include "../Components/CharacterControllerComponent.h"

// 共通の追加機能をSceneとPrefabで同じ形式に保存する。古いデータにキーが無ければ追加しない。
template<class Scene,class Entity> void save_entity_features(Scene& scene,Entity id,nlohmann::json& j)
{
    if (const auto* order = scene.template get<hierarchy_order_component>(id))
        j["hierarchy_order"] = order->index;
    if (const auto* ui = scene.template get<canvas_widget_component>(id))
        j["canvas_widget"] = {{"position", ui->position}, {"size", ui->size}, {"color", ui->color},
            {"text", ui->text}, {"visible", ui->visible}, {"hit_test", ui->hit_test}};
    if(auto* c=scene.template get<script_component>(id)) j["scripts"]=save_scripts(*c);
    if(auto* c=scene.template get<collider_component>(id)) j["collider"]={{"shape",int(c->shape)},
        {"center",{c->center[0],c->center[1],c->center[2]}},{"half_extents",{c->half_extents[0],c->half_extents[1],c->half_extents[2]}},
        {"radius",c->radius},{"height",c->height},{"layer",c->layer},{"mask",c->collision_mask},{"trigger",c->trigger},{"enabled",c->enabled}};
    if(auto* c=scene.template get<rigid_body_component>(id)) j["rigid_body"]={{"type",int(c->type)},{"mass",c->mass},
        {"velocity",{c->velocity[0],c->velocity[1],c->velocity[2]}},{"gravity_scale",c->gravity_scale},
        {"restitution",c->restitution},{"friction",c->friction},
        {"freeze_position",{c->freeze_position[0],c->freeze_position[1],c->freeze_position[2]}},{"enabled",c->enabled}};
}
template<class Scene,class Entity> void load_entity_features(Scene& scene,Entity id,const nlohmann::json& j)
{
    if (j.contains("hierarchy_order"))
        scene.template add<hierarchy_order_component>(id).index = j.at("hierarchy_order").template get<int>();
    if (j.contains("canvas_widget")) {
        const auto& data = j.at("canvas_widget");
        auto& ui = scene.template add<canvas_widget_component>(id);
        const auto read = [&](const char* key, float* dst, size_t count, float minimum) {
            const auto values = data.value(key, nlohmann::json::array());
            if (!values.is_array()) return;
            for (size_t i = 0; i < count && i < values.size(); ++i)
                dst[i] = (std::clamp)(values[i].template get<float>(), minimum, 1.f);
        };
        read("position", ui.position, 2, 0.f);
        read("size", ui.size, 2, .01f);
        read("color", ui.color, 4, 0.f);
        ui.text = data.value("text", ui.text);
        ui.visible = data.value("visible", true);
        ui.hit_test = data.value("hit_test", true);
    }
    if(j.contains("scripts")) scene.template add<script_component>(id)=load_scripts(j["scripts"]);
    auto read3=[](const nlohmann::json& a,float* v) { if(a.is_array()) for(size_t i=0;i<3 && i<a.size();++i) v[i]=a[i].template get<float>(); };
    if(j.contains("collider")) {
        auto& c=scene.template add<collider_component>(id);const auto& a=j["collider"];
        c.shape=static_cast<collider_shape>((std::clamp)(a.value("shape",0),0,3));
        read3(a.value("center",nlohmann::json::array()),c.center); read3(a.value("half_extents",nlohmann::json::array()),c.half_extents);
        c.radius=a.value("radius",c.radius); c.height=a.value("height",c.height); c.layer=a.value("layer",c.layer);
        c.collision_mask=a.value("mask",c.collision_mask); c.trigger=a.value("trigger",false); c.enabled=a.value("enabled",true);
    }
    if(j.contains("rigid_body")) {
        auto& c=scene.template add<rigid_body_component>(id);const auto& a=j["rigid_body"];
        c.type=static_cast<rigid_body_type>((std::clamp)(a.value("type",2),0,2));c.mass=a.value("mass",c.mass);
        read3(a.value("velocity",nlohmann::json::array()),c.velocity); c.gravity_scale=a.value("gravity_scale",c.gravity_scale);
        c.restitution=a.value("restitution",c.restitution); c.friction=a.value("friction",c.friction); c.enabled=a.value("enabled",true);
        if(a.contains("freeze_position")) for(size_t i=0;i<3 && i<a["freeze_position"].size();++i) c.freeze_position[i]=a["freeze_position"][i].template get<bool>();
    }
}
