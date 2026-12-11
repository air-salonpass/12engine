#include "../../Rendering/Editor/CanvasEditor.h"
#include "../../Rendering/Editor/ModelSelectionBounds.h"
#include "../../Rendering/Editor/ScenePicking.h"
#include "../../Rendering/tinygltf-release/tiny_gltf.h"
#include "../../Rendering/Terrain/TerrainDocument.h"
#include "../../Rendering/Scripting/EntityFeatures.h"
#include "../../Rendering/Scene/SceneRegistry.h"
#include "../../Rendering/Systems/PhysicsSystem.h"
#include <iostream>
#include <filesystem>
void require(bool x,const char* text){if(!x)throw std::runtime_error(text);}
int main()try{
    terrain_document terrain;terrain.reset();
    terrain.brush(0,0,3,4,0,0,.5f);float y=0;require(terrain.sample(0,0,y)&&std::abs(y-2)<.0001f,"raise");
    terrain.brush(0,0,3,2,1,0,.5f);require(terrain.sample(0,0,y)&&std::abs(y-1)<.0001f,"lower");
    auto round=terrain_document::load(terrain.save());require(round.heights==terrain.heights,"terrain roundtrip");
    float distance=100,point[3]{},origin[]{.2f,20,.3f},direction[]{0,-1,0};
    require(terrain.raycast(origin,direction,distance,point),"terrain ray");terrain.sample(origin[0],origin[2],y);
    require(std::abs(point[1]-y)<.0001f,"sample uses same triangle as ray");
    auto invalid=terrain.save();invalid["resolution"]=90000;bool rejected=false;
    try{terrain_document::load(invalid);}catch(...){rejected=true;}require(rejected,"invalid dimensions rejected");
    std::filesystem::create_directories("../Build/Authoring");terrain.export_gltf("../Build/Authoring/Terrain.gltf");
    std::ifstream file("../Build/Authoring/Terrain.gltf");nlohmann::json gltf;file>>gltf;
    require(gltf["accessors"][2]["count"]==32*32*6,"mesh index count");
    scene_registry scene;auto entity=scene.create_entity("ScriptObject");scene.add<transform_component>(entity).position[1]=10;
    using registry=scene_script_registry<scene_registry,scene_entity>;
    require(registry::types().count("engine.rotate")==1,"script registration");
    auto& scripts=scene.add<script_component>(entity);scripts.entries.push_back({"engine.rotate",true,registry::types().at("engine.rotate").defaults});
    registry::update(scene,entity,scripts,2);require(scene.transform(entity)->rotation[1]==90,"attached script runs");
    scripts.entries.push_back({"plugin.missing",false,{{"keep",42}}});
    scene.add<collider_component>(entity);scene.add<rigid_body_component>(entity);
    nlohmann::json saved;save_entity_features(scene,entity,saved);
    auto clone=scene.create_entity("Restored");scene.add<transform_component>(clone);load_entity_features(scene,clone,saved);
    require(scene.get<script_component>(clone)->entries[1].fields["keep"]==42,"unknown script preserved");
    auto duplicate=scene.duplicate(entity);scene.get<script_component>(duplicate)->entries[0].enabled=false;
    require(scene.get<script_component>(entity)->entries[0].enabled,"duplicate independence");
    scene.destroy(clone);scene.destroy(duplicate);
    terrain.reset();for(float& h:terrain.heights)h=3;
    physics_system physics;physics.set_terrain(&terrain);
    for(int i=0;i<180;++i)physics.update(scene,1.0f/60.0f);
    require(std::abs(scene.transform(entity)->position[1]-3.5f)<.001f,"rigidbody lands on terrain");
    physics_raycast_hit hit;require(physics.raycast(scene,origin,direction,100,1,hit,entity)&&std::abs(hit.point[1]-3)<.001f,"physics terrain ray");

    // 骨で移動した頂点を選択範囲へ含め 元のPOSITIONだけを見る不具合を防ぐ
    tinygltf::Model source;source.meshes.resize(1);source.meshes[0].primitives.resize(1);
    source.accessors.resize(3);source.bufferViews.resize(3);source.buffers.resize(3);
    const float position_values[]{0,1,0},weight_values[]{1,0,0,0};const unsigned char joint_values[]{0,0,0,0};
    const void* arrays[]{position_values,joint_values,weight_values};const size_t lengths[]{12,4,16};
    const char* attributes[]{"POSITION","JOINTS_0","WEIGHTS_0"};
    for(int i=0;i<3;++i){
        source.meshes[0].primitives[0].attributes[attributes[i]]=i;
        auto& a=source.accessors[i];a.bufferView=i;a.count=1;a.type=i==0?TINYGLTF_TYPE_VEC3:TINYGLTF_TYPE_VEC4;a.componentType=i==1?5121:5126;
        source.bufferViews[i].buffer=i;source.bufferViews[i].byteLength=lengths[i];
        source.buffers[i].data.resize(lengths[i]);std::memcpy(source.buffers[i].data.data(),arrays[i],lengths[i]);
    }
    struct selection_node {int mesh=-1,skin=-1;DirectX::XMFLOAT4X4 global_transform;};
    struct selection_skin {std::vector<int> joints;std::vector<DirectX::XMFLOAT4X4> inverse_bind_matrices;};
    std::vector<selection_node> nodes(2);std::vector<selection_skin> skins(1);
    nodes[0].mesh=0;nodes[0].skin=0;
    DirectX::XMStoreFloat4x4(&nodes[0].global_transform,DirectX::XMMatrixIdentity());
    DirectX::XMStoreFloat4x4(&nodes[1].global_transform,DirectX::XMMatrixTranslation(0,5,0));
    skins[0].joints={1};skins[0].inverse_bind_matrices.resize(1);
    DirectX::XMStoreFloat4x4(&skins[0].inverse_bind_matrices[0],DirectX::XMMatrixIdentity());
    model_selection_bounds selection;selection.load(source);DirectX::XMFLOAT3 low,high;
    require(selection.evaluate(nodes,skins,low,high)&&std::abs(low.y-6)<.0001f,"animated selection bounds");
    nodes[0].skin=-1;DirectX::XMStoreFloat4x4(&nodes[0].global_transform,DirectX::XMMatrixTranslation(3,0,0));
    require(selection.evaluate(nodes,skins,low,high)&&std::abs(low.x-3)<.0001f,"node selection bounds");
    transform_component selection_transform;selection_transform.position[0]=3;selection_transform.scale3[0]=-2;
    float ray_origin[]{3,0,-5},ray_direction[]{0,0,1},nearest=100;
    require(editor_picking::bounds(ray_origin,ray_direction,selection_transform,{-1,-1,-1},{1,1,1},nearest)&&std::abs(nearest-4)<.0001f,"mirrored model picking");
    transform_component room;nearest=4;
    require(!editor_picking::bounds(ray_origin,ray_direction,room,{-50,-50,-50},{50,50,50},nearest),"enclosing room does not hide nearer object");
    // 表示順の変更がSimulationの走査順に混ざらないことを確認する
    const auto ui_front = scene.create_entity("Front");
    const auto ui_back = scene.create_entity("Back");
    auto& front = scene.add<canvas_widget_component>(ui_front);
    front.position[0] = .4f;
    front.pressed = true;
    scene.add<hierarchy_order_component>(ui_front).index = 2;
    scene.add<hierarchy_order_component>(ui_back).index = 1;
    const auto ordered = editor_canvas::ordered(scene);
    require(ordered[0] == ui_back && ordered[1] == ui_front, "canvas display order");
    require(scene.entities()[1] == ui_front, "simulation order preserved");
    nlohmann::json canvas_data;
    save_entity_features(scene, ui_front, canvas_data);
    const auto restored_ui = scene.create_entity("Restored UI");
    load_entity_features(scene, restored_ui, canvas_data);
    const auto* restored = scene.get<canvas_widget_component>(restored_ui);
    require(restored && restored->position[0] == .4f && !restored->pressed, "canvas roundtrip without transient input");
    require(scene.get<hierarchy_order_component>(restored_ui)->index == 2, "canvas order roundtrip");
    const auto vertical = editor_canvas::cover_fraction(ImVec2(400,800), 2.f);
    require(vertical.x == .25f && vertical.y == 1.f, "narrow viewport covers without stretch");
    // COLLIDER_MESH 外接箱の空白では当たらず 三角形の上では落下物が止まる
    scene_registry mesh_scene;
    const auto ground = mesh_scene.create_entity("Triangle");
    mesh_scene.add_transform(ground);
    mesh_scene.add<collider_component>(ground).shape = collider_shape::mesh;
    collider_mesh_geometry geometry;
    geometry.faces.push_back({DirectX::XMFLOAT3{0,0,0}, {0,0,4}, {4,0,0}});
    DirectX::BoundingBox::CreateFromPoints(geometry.bounds, 3, geometry.faces[0].data(), sizeof(DirectX::XMFLOAT3));
    physics_system mesh_physics;
    mesh_physics.set_mesh_source([&](scene_entity id) { return id == ground ? &geometry : nullptr; });
    float through_gap[]{3,4,3}, through_face[]{1,4,1}, down[]{0,-1,0};
    physics_raycast_hit mesh_hit{};
    require(!mesh_physics.raycast(mesh_scene,through_gap,down,10,1,mesh_hit), "triangle empty corner");
    require(mesh_physics.raycast(mesh_scene,through_face,down,10,1,mesh_hit) &&
        std::abs(mesh_hit.distance-4)<.001f, "triangle ray distance");
    const auto falling = mesh_scene.create_entity("Falling");
    auto& pose = mesh_scene.add_transform(falling);
    pose.position[0]=1;pose.position[1]=2;pose.position[2]=1;
    mesh_scene.add<collider_component>(falling);
    mesh_scene.add<rigid_body_component>(falling).type = rigid_body_type::dynamic_body;
    for(int i=0;i<120;++i) mesh_physics.update(mesh_scene,1.f/60.f);
    require(std::abs(pose.position[1]-.5f)<.01f, "body support on triangle");
    terrain_document meadow;
    meadow.reset();
    meadow.heights[16*33+16] = -.3f;
    require(meadow.puddle_depth(16,16)>.29f && meadow.puddle_depth(17,16)==0.f, "puddles require an enclosed low point");
    const float earth[]{.25f,.17f,.09f};
    meadow.brush(0,0,3,4,4,0,.5f,earth,1.2f,true);
    require(meadow.grass && std::abs(meadow.grass_height_at(0,0)-1.2f)<.001f, "ground and grass paint share a stroke");
    meadow.brush(0,0,3,4,5,0,.5f,nullptr,0.f);
    meadow.export_gltf("../Build/Authoring/Meadow.gltf");
    std::ifstream meadow_file("../Build/Authoring/Meadow.gltf");
    nlohmann::json meadow_gltf;meadow_file>>meadow_gltf;
    require(meadow_gltf["meshes"][0]["primitives"].size()==2, "decorative grass primitive");
    const auto reopened=terrain_document::load(meadow.save());
    require(reopened.grass && reopened.grass_height_at(0,0)==0.f &&
        std::abs(reopened.ground_paint[16*33+16][1]-earth[1])<.0001f, "terrain paint persistence");
    const auto& painted_ground=meadow_gltf["meshes"][0]["primitives"][0];
    require(painted_ground["attributes"].contains("COLOR_0") && painted_ground["attributes"].contains("TEXCOORD_0"), "paint exports to glTF vertex color");
    const auto& blades=meadow_gltf["accessors"][4];
    const auto& buffer=meadow_gltf["bufferViews"][0];
    require(blades["byteOffset"].get<size_t>()+blades["count"].get<size_t>()*36==
        buffer["byteLength"].get<size_t>(), "grass accessor uses terrain vertex stride");
    std::cout<<"PASS: mesh collider and grass, canvas order/persistence/cover, animated/node bounds and mirrored picking, script registration/attachment/persistence/duplicate, terrain brush/mesh/triangle/ray/save, rigidbody support\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
