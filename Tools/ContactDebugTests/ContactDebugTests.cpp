#include "../../Rendering/Debug/ContactGeometry.h"
#include "../../Rendering/Debug/ContactDebugFrame.h"
#include <iostream>
#include <stdexcept>

static void require(bool condition,const char* message) { if (!condition) throw std::runtime_error(message); }
int main()
{
    using namespace engine_debug;
    try
    {
        const rect_xy rectangle{0,0,1,.5f};
        require(rectangle.contains(1,.5f) && !rectangle.contains(1.001f,0),"inclusive rectangle boundary");
        require(swept_circle_contact(2,0,-4,0,.3f),"fast projectile crossing");
        require(!swept_circle_contact(2,1,-4,0,.3f),"sweep outside radius");
        require(swept_circle_contact(.3f,0,0,0,.3f),"stationary grazing circle");
        unsigned random=123;
        const auto sample=[&]() { random=random*1664525u+1013904223u; return (int(random>>8)%20001-10000)/1000.f; };
        for (int i=0;i<20000;++i)
        {
            const float dx=sample(),dy=sample(),sx=sample(),sy=sample(),r=std::abs(sample());
            // 抽出前のゲームの演算順序と比較する。判定の改善や丸め変更を混ぜない。
            const float length=sx*sx+sy*sy;
            const float t=length>0.000001f ? (std::clamp)(-(dx*sx+dy*sy)/length,0.f,1.f) : 0.f;
            const float nx=dx+sx*t,ny=dy+sy*t;
            require(swept_circle_contact(dx,dy,sx,sy,r)==!(nx*nx+ny*ny>r*r),"original sweep compatibility");
        }
        contact_debug_frame frame;
        frame.add(contact_role::attack,contact_shape::rectangle,0,0,.5f,.3f,.4f);
        require(!frame.count,"disabled capture has no records");
        frame.enabled=true;
        for (int i=0;i<260;++i) frame.add(contact_role::attack,contact_shape::point,0,0,.5f);
        require(frame.count==256 && frame.dropped==4,"bounded diagnostic storage");
        frame.clear(); require(frame.count==0 && frame.enabled,"clear retains UI setting");
        ImGui::CreateContext();
        auto& io=ImGui::GetIO(); io.IniFilename=nullptr; io.DisplaySize=ImVec2(1280,720); io.DeltaTime=1.f/60;
        unsigned char* pixels; int w,h; io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
        ImGui::NewFrame();
        auto* draw=ImGui::GetForegroundDrawList();
        world_overlay overlay{draw,DirectX::XMMatrixIdentity(),ImVec2(0,0),ImVec2(1280,720)};
        ImVec2 projected;
        require(overlay.project(0,0,.5f,projected) && projected.x==640 && projected.y==360,"viewport projection");
        require(!overlay.project(0,0,-1,projected),"reject behind near plane");
        frame.add(contact_role::hurt,contact_shape::circle,0,0,.5f,.3f);
        frame.show_hurt=false; const int before=draw->VtxBuffer.Size; frame.draw(overlay);
        require(draw->VtxBuffer.Size==before,"hidden category emits no geometry");
        frame.show_hurt=true; frame.draw(overlay);
        require(draw->VtxBuffer.Size>before,"green target emits projected geometry");
        frame.clear(); frame.add(contact_role::attack,contact_shape::rectangle,0,0,.5f,.4f,.3f); frame.draw(overlay);
        ImGui::Render(); ImGui::DestroyContext();
        std::cout<<"PASS contact debug: old sweep compatibility / bounds / category / projection / filled geometry\n"; return 0;
    }
    catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; if (ImGui::GetCurrentContext()) ImGui::DestroyContext(); return 1; }
}
