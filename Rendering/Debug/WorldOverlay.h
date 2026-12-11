#pragma once
#include "../imgui/imgui.h"
#include <DirectXMath.h>
#include <cmath>
#include <algorithm>

namespace engine_debug
{
// 3D座標を、完成映像を表示している矩形へ写す。Scene/Game/Releaseで同じ描画口を使う。
// 診断用の最前面重ね描きであり深度テストはしない。near/far外の頂点は描かない。
struct world_overlay
{
    ImDrawList* draw;
    DirectX::XMMATRIX vp;
    ImVec2 origin,size;
    bool project(float x,float y,float z,ImVec2& out) const
    {
        using namespace DirectX;
        XMFLOAT4 clip; XMStoreFloat4(&clip,XMVector4Transform(XMVectorSet(x,y,z,1),vp));
        if (!std::isfinite(clip.w) || clip.w<=0.00001f || clip.z<=0 || clip.z>=clip.w) return false;
        out=ImVec2(origin.x+(clip.x/clip.w+1)*.5f*size.x,origin.y+(1-clip.y/clip.w)*.5f*size.y);
        return std::isfinite(out.x) && std::isfinite(out.y);
    }
    void line(const DirectX::XMFLOAT3& a,const DirectX::XMFLOAT3& b,ImU32 color,float width=1.5f) const
    { ImVec2 p,q; if (project(a.x,a.y,a.z,p) && project(b.x,b.y,b.z,q)) draw->AddLine(p,q,color,width); }
    void polygon(const DirectX::XMFLOAT3* points,int count,ImU32 color,bool fill=true) const
    {
        ImVec2 screen[64]; if (count<3 || count>64) return;
        for (int i=0;i<count;++i) if (!project(points[i].x,points[i].y,points[i].z,screen[i])) return;
        float area=0;
        for (int i=0;i<count;++i) { const auto& p=screen[i]; const auto& q=screen[(i+1)%count]; area+=p.x*q.y-q.x*p.y; }
        if (area<0) std::reverse(screen,screen+count); // ImGuiの半透明面と縁を時計回りにそろえる。
        if (fill) draw->AddConvexPolyFilled(screen,count,(color & 0x00ffffffu) | (35u<<24));
        draw->AddPolyline(screen,count,color,true,1.8f);
    }
    void rectangle(float x,float y,float z,float half_x,float half_y,ImU32 color) const
    {
        const DirectX::XMFLOAT3 p[]{{x-half_x,y-half_y,z},{x+half_x,y-half_y,z},{x+half_x,y+half_y,z},{x-half_x,y+half_y,z}};
        polygon(p,4,color);
    }
    void circle(float x,float y,float z,float radius,ImU32 color) const
    {
        DirectX::XMFLOAT3 p[32];
        for (int i=0;i<32;++i) { const float a=i*DirectX::XM_2PI/32; p[i]={x+std::cos(a)*radius,y+std::sin(a)*radius,z}; }
        polygon(p,32,color);
    }
    void point(float x,float y,float z,ImU32 color) const
    { ImVec2 p; if (project(x,y,z,p)) { draw->AddCircleFilled(p,4,color); draw->AddCircle(p,7,color,12); } }
    void box(DirectX::FXMMATRIX world,ImU32 color) const
    {
        using namespace DirectX; XMFLOAT3 p[8];
        for (int i=0;i<8;++i) XMStoreFloat3(&p[i],XMVector3TransformCoord(XMVectorSet((i&1)? .5f:-.5f,(i&2)? .5f:-.5f,(i&4)? .5f:-.5f,1),world));
        for (int i=0;i<8;++i) for (int bit=1;bit<=4;bit*=2) if (!(i&bit)) line(p[i],p[i|bit],color,1);
    }
};
}
