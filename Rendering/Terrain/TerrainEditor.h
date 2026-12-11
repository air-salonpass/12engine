#pragma once
#include "TerrainDocument.h"
#include "../imgui/imgui.h"
#include <filesystem>

// 高さを上から塗る専用ツール。1ストロークを1回のUndoにまとめ、離したときだけ3D反映を要求する。
struct terrain_editor
{
    terrain_document document;
    bool open=false, apply_requested=false, painting=false;
    float radius=3,strength=3,level=0;
    int mode=0;
    float paint_color[3]{.20f,.30f,.10f};
    float paint_grass_height=.65f;
    bool grass_with_color=true;
    std::vector<terrain_document> undo,redo;
    std::string error;
    static constexpr const char* mesh_path="resources/generated/EditorTerrain.gltf";
    static constexpr const char* data_path="resources/generated/EditorTerrain.terrain.json";
    void checkpoint() {if(undo.size()>=32)undo.erase(undo.begin());undo.push_back(document);redo.clear();}
    void draw()
    {
        if(painting&&!ImGui::IsMouseDown(0)){painting=false;apply_requested=true;}
        if(!open) return;
        ImGui::SetNextWindowSize(ImVec2(480,660),ImGuiCond_FirstUseEver);
        if(!ImGui::Begin(u8"Terrain 地形制作",&open)){ImGui::End();return;}
        ImGui::TextWrapped(u8"上から見た地形を左ドラッグで塗ります。離すと3Dへ反映。穴・洞窟・張り出しは作れません。");
        if(ImGui::Button(u8"新しい平地（33×33）")){checkpoint();document.reset();apply_requested=true;}
        ImGui::SameLine();if(ImGui::Button(u8"起伏の見本")){
            checkpoint();document.reset();
            for(int z=0;z<document.resolution;++z)for(int x=0;x<document.resolution;++x)
                document.heights[size_t(z)*document.resolution+x]=1.4f+1.3f*std::sin(x*.18f)*std::cos(z*.21f);
            apply_requested=true;
        }
        ImGui::SameLine();
        if(ImGui::Button(u8"山と谷の地形")) {
            checkpoint();
            document.reset(65);
            document.size=320;
            document.grass=true;
            for(int z=0;z<65;++z) for(int x=0;x<65;++x) {
                const float valley=32.f+std::sin(z*.12f)*5.f;
                const float wall=1-std::exp(-std::pow((x-valley)/17.f,4.f));
                document.heights[size_t(z)*65+x]=wall*(33.f+12.f*std::sin(z*.18f+x*.23f))+2.f*std::sin(z*.25f);
            }
            apply_requested=true;
        }
        bool enabled=document.enabled;if(ImGui::Checkbox(u8"地形を表示・接地判定",&enabled)){checkpoint();document.enabled=enabled;apply_requested=true;}
        bool grass = document.grass;
        if (ImGui::Checkbox(u8"草を生やす", &grass)) {
            checkpoint();
            document.grass = grass;
            apply_requested = true;
        }
        const char* modes[]={u8"盛る",u8"削る",u8"高さを揃える",u8"なだらかにする",u8"地面の色を塗る",u8"草丈を塗る"};
        ImGui::Combo(u8"ブラシ",&mode,modes,6);
        ImGui::SliderFloat(u8"半径（m）",&radius,.25f,(std::max)(16.f,document.size*.25f));
        ImGui::SliderFloat(u8"強さ",&strength,.1f,20);
        if(mode==2)ImGui::SliderFloat(u8"揃える高さ（m）",&level,-terrain_document::height_limit,terrain_document::height_limit);
        float size=document.size;
        if(ImGui::DragFloat(u8"地形の幅（m）",&size,.2f,1,1024)){if(ImGui::IsItemActivated())checkpoint();document.size=size;apply_requested=true;}
        if(mode==4) ImGui::Checkbox(u8"色と一緒に草を塗る",&grass_with_color);
        if(mode==5 || (mode==4 && grass_with_color)) {
            if(ImGui::InputFloat(u8"塗る草丈（m）",&paint_grass_height,.05f,.25f,"%.2f"))
                paint_grass_height=(std::clamp)(paint_grass_height,0.f,3.f);
            ImGui::TextUnformatted(u8"0 mで草を取り除く");
        }
        if(mode==4) {
            ImGui::ColorEdit3(u8"塗る地面の色",paint_color);
            if(ImGui::Button(u8"地面全体に適用")) {
                checkpoint();
                std::copy_n(paint_color,3,document.color);
                document.ground_paint.clear();
                if(grass_with_color) {
                    document.grass_height=paint_grass_height;
                    document.grass_paint.clear();
                    if(paint_grass_height>0) document.grass=true;
                }
                apply_requested=true;
            }
        }
        if(mode==5) {
            if(ImGui::Button(u8"草全体に適用")) {
                checkpoint();
                document.grass_height=paint_grass_height;
                document.grass_paint.clear();
                if(paint_grass_height>0) document.grass=true;
                apply_requested=true;
            }
        }
        if(ImGui::Button(u8"地形Undo")&&!undo.empty()){redo.push_back(document);document=undo.back();undo.pop_back();apply_requested=true;}
        ImGui::SameLine();if(ImGui::Button(u8"地形Redo")&&!redo.empty()){undo.push_back(document);document=redo.back();redo.pop_back();apply_requested=true;}
        try {
            if(ImGui::Button(u8"地形ファイルへ保存")) {
                std::filesystem::create_directories("resources/generated");std::ofstream out(data_path);if(!out)throw std::runtime_error("Cannot save terrain");out<<document.save().dump(2);
            }
            ImGui::SameLine();if(ImGui::Button(u8"地形ファイルを開く")){
                std::ifstream in(data_path);if(!in)throw std::runtime_error("Terrain file not found");nlohmann::json j;in>>j;auto candidate=terrain_document::load(j);checkpoint();document=std::move(candidate);apply_requested=true;
            }
        } catch(const std::exception& e){error=e.what();}
        if(!error.empty())ImGui::TextWrapped("%s",error.c_str());
        const float width=(std::min)(ImGui::GetContentRegionAvail().x,400.0f);
        const ImVec2 start=ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("height_canvas",ImVec2(width,width));
        auto* draw=ImGui::GetWindowDrawList();
        if(document.valid())for(int z=0;z<document.resolution-1;++z)for(int x=0;x<document.resolution-1;++x){
            float h=std::clamp(.35f+document.at(x,z)*.035f,0.05f,1.0f);
            const float step=width/(document.resolution-1);
            const size_t index=size_t(z)*document.resolution+x;
            ImVec4 preview(h*.65f,h,h*.55f,1);
            if(mode==4) {
                const auto tint=document.ground_paint.empty()?std::array<float,3>{document.color[0],document.color[1],document.color[2]}:document.ground_paint[index];
                preview=ImVec4(std::sqrt(tint[0]),std::sqrt(tint[1]),std::sqrt(tint[2]),1);
            }
            if(mode==5) {
                const float blade=document.grass_paint.empty()?document.grass_height:document.grass_paint[index];
                preview=ImVec4(.12f,.17f+blade*.25f,.10f,1);
            }
            draw->AddRectFilled(ImVec2(start.x+x*step,start.y+z*step),ImVec2(start.x+(x+1)*step,start.y+(z+1)*step),ImGui::ColorConvertFloat4ToU32(preview));
        }
        if(ImGui::IsItemHovered() && document.enabled){
            const auto mouse=ImGui::GetIO().MousePos;
            draw->AddCircle(mouse,radius/document.size*width,IM_COL32(255,230,120,255),32,2);
            if(ImGui::IsMouseDown(0)){
                if(!painting){checkpoint();painting=true;}
                document.brush(((mouse.x-start.x)/width-.5f)*document.size,((mouse.y-start.y)/width-.5f)*document.size,radius,strength,mode,level,(std::min)(ImGui::GetIO().DeltaTime,.05f),paint_color,paint_grass_height,grass_with_color);
            }
        }
        ImGui::TextWrapped(u8"地形はScene全体のデータです。物体のPrefabとは別に保存します。3D反映時は短い読込みが入ります。");
        ImGui::End();
    }
};
