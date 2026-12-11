#include "NativePreview.h"

#include <algorithm>
#include <filesystem>

void native_preview12::apply_terrain_edit()
{
    auto device=renderer_.device();
    const auto completed=device->graphics_queue().completed_value();
    retired_terrain_.erase(std::remove_if(retired_terrain_.begin(),retired_terrain_.end(),
        [&](const auto& terrain){return terrain.graphics_fence<=completed;}),retired_terrain_.end());
    if (walk_test_) return;

    if (terrain_build_.valid()) {
        if (terrain_build_.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
        auto result=terrain_build_.get();
        // PERF_TERRAIN_BUILD 作成中に別のSceneを開いたり塗り直したりしたら 古い結果を反映しない
        if (!terrain_editor_.apply_requested) {
            if (!result.model) {
                terrain_editor_.error=std::move(result.error);
                return;
            }
            scene_entity terrain_entity=null_scene_entity;
            scene_.for_each<model_renderer_component>([&](scene_entity id,const auto& renderer) {
                if (renderer.asset_path==terrain_editor::mesh_path) terrain_entity=id;
            });
            if (auto previous=model_resources_.find(terrain_editor::mesh_path))
                retired_terrain_.push_back({renderer_.latest_submission(),std::move(previous)});
            model_resources_.insert_loaded(terrain_editor::mesh_path,std::move(result.model));
            if (terrain_entity==null_scene_entity) {
                terrain_entity=scene_.create_entity("Terrain");
                scene_.add_transform(terrain_entity);
                scene_.add_model_renderer(terrain_entity);
            }
            auto& renderer=*scene_.renderer(terrain_entity);
            renderer.asset_path=terrain_editor::mesh_path;
            renderer.visible=true;
            // 描画と接地判定を同じフレームで切り替える
            applied_terrain_=std::move(result.document);
            terrain_editor_.error.clear();
        }
    }
    if (!terrain_editor_.apply_requested || model_resources_.loading()) return;
    terrain_editor_.apply_requested=false;
    if (!terrain_editor_.document.enabled) {
        scene_.for_each<model_renderer_component>([](scene_entity,auto& renderer) {
            if (renderer.asset_path==terrain_editor::mesh_path) renderer.visible=false;
        });
        applied_terrain_=terrain_editor_.document;
        terrain_editor_.error.clear();
        return;
    }

    if (terrain_editor_.document.same_surface(applied_terrain_)) {
        bool already_visible=false;
        scene_.for_each<model_renderer_component>([&](scene_entity,const auto& renderer) {
            if (renderer.asset_path==terrain_editor::mesh_path && renderer.visible) already_visible=true;
        });
        if (already_visible) return;
    }

    // PERF_TERRAIN_BUILD 地形の生成とCopy Queueの待機は専用のワーカーに任せる
    // GPUへ渡す前の地形はコピーにして Main Threadのブラシと競合させない
    try {
        terrain_build_=std::async(std::launch::async,[device,document=terrain_editor_.document]() mutable {
            terrain_build_result result;
            result.document=std::move(document);
            const auto scratch="resources/generated/EditorTerrain-build-"+std::to_string(GetCurrentProcessId())+".gltf";
            try {
                std::filesystem::create_directories("resources/generated");
                result.document.export_gltf(scratch);
                auto model=std::make_shared<gltf_model12>(device);
                if (model->load(scratch)) result.model=std::move(model);
                else result.error=model->error();
            } catch (const std::exception& error) {
                result.error=error.what();
            }
            std::error_code cleanup_error;
            std::filesystem::remove(scratch,cleanup_error);
            return result;
        });
    } catch (const std::exception& error) {
        terrain_editor_.error=error.what();
    }
}
