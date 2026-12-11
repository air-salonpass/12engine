#pragma once
#include "WorldOverlay.h"
#include <array>

namespace engine_debug
{
enum class contact_role { hurt,attack,throw_range,push };
enum class contact_shape { point,rectangle,circle,line };
struct contact_primitive
{
    contact_role role; contact_shape shape;
    float x,y,z,a,b; bool eligible=true;
};
// 直近1固定更新の診断用スナップショット。戦闘State・Scene・Prefab・Undoに保存しない。
// 実判定を行うSystemが、そこで使用した座標と範囲を渡す。描画からゲーム状態を逆変更しない。
struct contact_debug_frame
{
    bool enabled=false,show_attack=true,show_hurt=true,show_throw=true,show_push=true;
    std::array<contact_primitive,256> primitives{};
    unsigned count=0,dropped=0;
    void clear() { count=dropped=0; }
    void add(contact_role role,contact_shape shape,float x,float y,float z,float a=0,float b=0,bool eligible=true)
    {
        if (!enabled) return;
        if (count<primitives.size()) primitives[count++]={role,shape,x,y,z,a,b,eligible}; else ++dropped;
    }
    void draw(const world_overlay& overlay) const
    {
        if (!enabled) return;
        for (unsigned i=0;i<count;++i)
        {
            const auto& p=primitives[i];
            if ((p.role==contact_role::hurt && !show_hurt) || (p.role==contact_role::attack && !show_attack) ||
                (p.role==contact_role::throw_range && !show_throw) || (p.role==contact_role::push && !show_push)) continue;
            ImU32 color=p.role==contact_role::hurt ? IM_COL32(45,255,90,235) :
                p.role==contact_role::attack ? IM_COL32(255,50,50,235) :
                p.role==contact_role::throw_range ? IM_COL32(255,205,45,220) : IM_COL32(70,180,255,220);
            if (!p.eligible) color=(color & 0x00ffffffu) | (85u<<24);
            switch(p.shape)
            {
            case contact_shape::point: overlay.point(p.x,p.y,p.z,color); break;
            case contact_shape::rectangle: overlay.rectangle(p.x,p.y,p.z,p.a,p.b,color); break;
            case contact_shape::circle: overlay.circle(p.x,p.y,p.z,p.a,color); break;
            case contact_shape::line: overlay.line({p.x,p.y,p.z},{p.a,p.b,p.z},color,3); break;
            }
        }
    }
};
}
