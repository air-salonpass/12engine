#pragma once
#include "ScriptRegistry.h"
#include "../imgui/imgui.h"

// 型名は保存キーとして使い 表示名と説明は編集者が機能を見つけるために使う
template<class Scene,class Entity,class BeforeEdit>
void draw_script_inspector(Scene& scene,Entity id,BeforeEdit before)
{
    using registry = scene_script_registry<Scene, Entity>;
    if (!scene.transform(id)) return;
    ImGui::PushID(static_cast<int>(id));
    ImGui::SeparatorText(u8"スクリプト");
    static ImGuiTextFilter search;
    if (ImGui::Button(u8"スクリプトを追加", ImVec2(-FLT_MIN, 0))) {
        search.Clear();
        ImGui::OpenPopup("ScriptPicker");
    }
    ImGui::SetNextWindowSize(ImVec2(380, 270), ImGuiCond_Appearing);
    if (ImGui::BeginPopup("ScriptPicker")) {
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##ScriptSearch", u8"名前・用途・登録IDで検索",
            search.InputBuf, sizeof(search.InputBuf))) search.Build();

        ImGui::Separator();
        ImGui::BeginChild("ScriptResults");
        size_t matches = 0;
        for (const auto& [key, type] : registry::types()) {
            const std::string searchable = type.label + " " + type.category + " " + key + " " + type.description;
            if (!search.PassFilter(searchable.c_str())) continue;
            ++matches;
            ImGui::PushID(key.c_str());
            const auto label = type.category.empty() ? type.label : type.label + "  /  " + type.category;
            if (ImGui::Selectable((label + "###ChooseScript").c_str())) {
                before();
                scene.template add<script_component>(id).entries.push_back({key, true, type.defaults});
                ImGui::CloseCurrentPopup();
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
                ImGui::BeginTooltip();
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 300.0f);
                if (!type.description.empty()) ImGui::TextUnformatted(type.description.c_str());
                ImGui::TextDisabled("%s", key.c_str());
                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
            }
            if (!type.description.empty()) ImGui::TextWrapped("%s", type.description.c_str());
            ImGui::Spacing();
            ImGui::PopID();
        }
        if (!matches) ImGui::TextDisabled(u8"該当するスクリプトがありません");
        ImGui::EndChild();
        ImGui::EndPopup();
    }
    auto* c=scene.template get<script_component>(id);
    if (!c || c->entries.empty()) {
        ImGui::TextDisabled(u8"追加済みのスクリプトはありません");
        ImGui::PopID();
        return;
    }
    int remove=-1;
    for(size_t i=0;i<c->entries.size();++i) {
        auto& s=c->entries[i]; ImGui::PushID(int(i));
        auto type=registry::types().find(s.type);
        const std::string name = type == registry::types().end() ? s.type : type->second.label;
        if (!ImGui::CollapsingHeader((name + "###ScriptDetails").c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::PopID();
            continue;
        }
        if (type != registry::types().end() && !type->second.description.empty())
            ImGui::TextWrapped("%s", type->second.description.c_str());
        bool enabled=s.enabled;
        bool enabled_changed=ImGui::Checkbox(u8"有効",&enabled);
        if(ImGui::IsItemActivated())before();if(enabled_changed)s.enabled=enabled;
        ImGui::SameLine(); if(ImGui::Button(u8"取り外す")){before();remove=int(i);}
        if(type==registry::types().end()) ImGui::TextWrapped(u8"未登録のため実行しません 保存値は残ります 対応するcppをビルドに追加してください");
        for(auto it=s.fields.begin();it!=s.fields.end();++it) {
            if(it->is_number()) {
                float value=it->template get<float>();
                bool changed=ImGui::DragFloat(it.key().c_str(),&value,.02f);
                if(ImGui::IsItemActivated())before();if(changed)*it=value;
            } else if(it->is_boolean()) {
                bool value=it->template get<bool>();
                bool changed=ImGui::Checkbox(it.key().c_str(),&value);
                if(ImGui::IsItemActivated())before();if(changed)*it=value;
            }
        }
        ImGui::PopID();
    }
    if(remove>=0) {c->entries.erase(c->entries.begin()+remove);}
    ImGui::PopID();
}
