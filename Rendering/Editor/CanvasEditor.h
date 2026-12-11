#pragma once

#include "../Components/CanvasWidgetComponent.h"
#include "../Scene/Entity.h"
#include "../imgui/imgui.h"
#include <algorithm>
#include <limits>
#include <utility>
#include <limits>
#include <utility>
#include <vector>

namespace editor_canvas
{
struct viewport
{
    ImVec2 origin, size;

    ImVec2 point(float x, float y) const
    {
        return { origin.x + x * size.x, origin.y + y * size.y };
    }
};

inline ImVec2 cover_fraction(ImVec2 size, float aspect)
{
    const float ratio = size.x / size.y / aspect;
    return { (std::min)(ratio, 1.f), (std::min)(1.f / ratio, 1.f) };
}

template<class Scene>
std::vector<scene_entity> ordered(Scene& scene)
{
    auto rows = scene.entities();
    const auto rank = [&](scene_entity id) {
        const auto* order = scene.template get<hierarchy_order_component>(id);
        return order ? order->index : (std::numeric_limits<int>::max)();
    };
    std::stable_sort(rows.begin(), rows.end(), [&](auto a, auto b) { return rank(a) < rank(b); });
    return rows;
}

struct reorder
{
    scene_entity source = null_scene_entity, target = null_scene_entity;
    bool after = false;

    // 行の上半分なら手前 下半分なら後ろへ挿入する
    void row(scene_entity id)
    {
        const auto lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("HIERARCHY_ROW", &id, sizeof(id));
            ImGui::TextUnformatted(u8"行の上側または下側へ移動");
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginDragDropTarget()) {
            if (const auto* payload = ImGui::AcceptDragDropPayload("HIERARCHY_ROW")) {
                source = *static_cast<const scene_entity*>(payload->Data);
                target = id;
                after = ImGui::GetIO().MousePos.y >= (lo.y + hi.y) * .5f;
            }
            ImGui::EndDragDropTarget();
        }
    }

    template<class Scene, class Before>
    void apply(Scene& scene, Before before)
    {
        if (source == target || !scene.valid(source) || !scene.valid(target)) return;
        auto rows = ordered(scene);
        rows.erase(std::find(rows.begin(), rows.end(), source));
        rows.insert(std::find(rows.begin(), rows.end(), target) + (after ? 1 : 0), source);
        before();
        for (size_t i = 0; i < rows.size(); ++i)
            scene.template add<hierarchy_order_component>(rows[i]).index = int(i);
    }
};

template<class Scene>
scene_entity draw(Scene& scene, ImDrawList* draw_list, viewport area, bool hover, bool editing,
    scene_entity selected = null_scene_entity)
{
    if (!draw_list || area.size.x <= 1 || area.size.y <= 1) return null_scene_entity;
    const auto mouse = ImGui::GetIO().MousePos;
    scene_entity hit = null_scene_entity;
    draw_list->PushClipRect(area.origin, area.point(1, 1), true);
    // 下の行ほど後から描く 重なった位置では最後に描いた判定を返す
    for (auto id : ordered(scene)) {
        const auto* ui = scene.template get<canvas_widget_component>(id);
        if (!ui || !ui->visible) continue;
        const auto lo = area.point(ui->position[0], ui->position[1]);
        const auto hi = area.point(ui->position[0] + ui->size[0], ui->position[1] + ui->size[1]);
        const bool inside = hover && mouse.x >= lo.x && mouse.y >= lo.y && mouse.x < hi.x && mouse.y < hi.y;
        if (inside && (editing || ui->hit_test)) hit = id;
        draw_list->AddRectFilled(lo, hi, ImGui::GetColorU32(ImVec4(ui->color[0], ui->color[1], ui->color[2], ui->color[3])));
        if (editing && (ui->hit_test || id == selected))
            draw_list->AddRect(lo, hi, id == selected ? IM_COL32(255,220,90,255) : IM_COL32(90,225,130,220));
        const ImVec4 text_clip(lo.x, lo.y, hi.x, hi.y);
        draw_list->AddText(nullptr, 0, { lo.x + 6, lo.y + 4 }, IM_COL32_WHITE, ui->text.c_str(), nullptr, 0, &text_clip);
    }
    draw_list->PopClipRect();
    return hit;
}

template<class Scene>
void reset_input(Scene& scene)
{
    scene.template for_each<canvas_widget_component>([](scene_entity, auto& ui) { ui.pressed = false; });
}

template<class Scene>
void press(Scene& scene, scene_entity hit)
{
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        if (auto* ui = scene.template get<canvas_widget_component>(hit)) ui->pressed = true;
}

struct move_tool
{
    scene_entity active = null_scene_entity;
    bool recorded = false;

    template<class Scene, class Before>
    void update(Scene& scene, scene_entity hit, ImVec2 size, Before before)
    {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            active = null_scene_entity;
            return;
        }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            active = hit;
            recorded = false;
        }
        if (size.x <= 1 || size.y <= 1 || !ImGui::IsMouseDragging(ImGuiMouseButton_Left)) return;
        auto* ui = scene.template get<canvas_widget_component>(active);
        const auto delta = ImGui::GetIO().MouseDelta;
        if (!ui || (delta.x == 0 && delta.y == 0)) return;
        if (!recorded) { before(); recorded = true; }
        ui->position[0] = (std::clamp)(ui->position[0] + delta.x / size.x, 0.f, 1.f);
        ui->position[1] = (std::clamp)(ui->position[1] + delta.y / size.y, 0.f, 1.f);
    }
};

template<class Scene, class Before>
void inspector(Scene& scene, scene_entity id, Before before)
{
    if (!scene.valid(id)) return;
    auto* ui = scene.template get<canvas_widget_component>(id);
    if (!ui) {
        if (ImGui::Button(u8"2D UIを追加")) {
            before();
            scene.template add<canvas_widget_component>(id);
        }
        return;
    }
    if (!ImGui::CollapsingHeader(u8"2D UI", ImGuiTreeNodeFlags_DefaultOpen)) return;
    auto edited = *ui;
    char label[256]{};
    edited.text.copy(label, sizeof(label) - 1);
    if (ImGui::InputText(u8"表示文字", label, sizeof(label))) edited.text = label;
    ImGui::SliderFloat2(u8"位置", edited.position, 0.f, 1.f, "%.2f");
    ImGui::SliderFloat2(u8"幅と高さ", edited.size, .01f, 1.f, "%.2f");
    ImGui::ColorEdit4(u8"色", edited.color);
    ImGui::Checkbox(u8"表示する", &edited.visible);
    ImGui::Checkbox(u8"クリック判定", &edited.hit_test);
    if (edited.text != ui->text || edited.visible != ui->visible || edited.hit_test != ui->hit_test ||
        !std::equal(edited.position, edited.position + 2, ui->position) ||
        !std::equal(edited.size, edited.size + 2, ui->size) ||
        !std::equal(edited.color, edited.color + 4, ui->color)) {
        before();
        *ui = std::move(edited);
    }
    if (ImGui::Button(u8"2D UIを外す")) {
        before();
        scene.template remove<canvas_widget_component>(id);
    }
}
}
