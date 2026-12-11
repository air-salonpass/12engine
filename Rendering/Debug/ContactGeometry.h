#pragma once
#include <algorithm>
#include <cmath>

namespace engine_debug
{
// 判定と可視化で同じ値を使うための、GPUやEntityを持たない2D形状。
// zはここでは判定しない。横スクロール格闘の既存X/Y条件を3D衝突へ変更しないため。
struct rect_xy
{
    float x=0,y=0,half_x=0,half_y=0;
    bool contains(float px,float py) const
    { return !(std::abs(px-x)>half_x || std::abs(py-y)>half_y); }
};
inline bool swept_circle_contact(float dx,float dy,float step_x,float step_y,float radius)
{
    const float length_sq=step_x*step_x+step_y*step_y;
    const float backtrack=length_sq>0.000001f ?
        (std::clamp)(-(dx*step_x+dy*step_y)/length_sq,0.0f,1.0f) : 0.0f;
    const float nearest_x=dx+step_x*backtrack,nearest_y=dy+step_y*backtrack;
    return !(nearest_x*nearest_x+nearest_y*nearest_y>radius*radius);
}
}
