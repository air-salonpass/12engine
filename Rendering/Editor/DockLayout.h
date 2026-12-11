#pragma once
#include "../imgui/imgui.h"
#include "../imgui/imgui_internal.h"

namespace editor_docking {
inline bool& two_views(){static bool value=false;return value;}
inline bool& reset_requested(){static bool value=false;return value;}
// 同じnodeへScene/Gameを登録するとタブになるタブを左右へ落とせば2画面に分割できる
// Platform Viewportは有効にしない各ビューは同じexeウィンドウ内で移動・分割する
inline void begin(float toolbar_height)
{
    auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x,viewport->Pos.y+toolbar_height));
    ImGui::SetNextWindowSize(ImVec2(viewport->Size.x,viewport->Size.y-toolbar_height));
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));
    // 背面に完成映像を描くGame側でもDockの背景で映像を覆わない
    ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(0,0,0,0));
    ImGui::Begin("##AuthoringDockHost",nullptr,ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoTitleBar|
        ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|
        ImGuiWindowFlags_NoBringToFrontOnFocus|ImGuiWindowFlags_NoNavFocus|ImGuiWindowFlags_NoBackground);
    const ImGuiID id=ImGui::GetID("AuthoringWorkspace");
    if(reset_requested() || !ImGui::DockBuilderGetNode(id)) {
        reset_requested()=false;
        ImGui::DockBuilderRemoveNode(id);
        ImGui::DockBuilderAddNode(id,ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(id,ImGui::GetContentRegionAvail());
        ImGuiID middle=id,left=0,right=0,bottom=0;
        ImGui::DockBuilderSplitNode(middle,ImGuiDir_Right,.23f,&right,&middle);
        ImGui::DockBuilderSplitNode(middle,ImGuiDir_Left,.20f,&left,&middle);
        ImGui::DockBuilderSplitNode(middle,ImGuiDir_Down,.25f,&bottom,&middle);
        ImGui::DockBuilderDockWindow("Hierarchy",left);
        ImGui::DockBuilderDockWindow("Inspector",right);
        ImGui::DockBuilderDockWindow("Project",bottom);
        ImGuiID game=middle;
        if(two_views()) ImGui::DockBuilderSplitNode(middle,ImGuiDir_Right,.5f,&game,&middle);
        ImGui::DockBuilderDockWindow("Scene View",middle);
        ImGui::DockBuilderDockWindow("Game View",game);
        ImGui::DockBuilderFinish(id);
    }
    ImGui::DockSpace(id,ImVec2(0,0),ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::End(); ImGui::PopStyleColor(); ImGui::PopStyleVar();
}
}
