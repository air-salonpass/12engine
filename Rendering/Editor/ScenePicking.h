#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include "../Components/TransformComponent.h"

namespace editor_picking {
// WorldのRayをモデルのLocalへ戻し Boundsと交差する最短距離を得る
// Colliderの無い装飾モデルも選択できる三角形単位の選択ではなくモデル境界で選ぶ
inline bool bounds(const float* origin,const float* direction,const transform_component& tr,
    DirectX::XMFLOAT3 low,DirectX::XMFLOAT3 high,float& nearest)
{
    using namespace DirectX;
    auto world=XMMatrixScaling(tr.scale3[0],tr.scale3[1],tr.scale3[2])*
        XMMatrixRotationRollPitchYaw(XMConvertToRadians(tr.rotation[0]),XMConvertToRadians(tr.rotation[1]),XMConvertToRadians(tr.rotation[2]))*
        XMMatrixTranslation(tr.position[0],tr.position[1],tr.position[2]);
    XMVECTOR determinant;auto inv=XMMatrixInverse(&determinant,world);
    if(std::abs(XMVectorGetX(determinant))<1e-10f)return false;
    XMFLOAT3 o,d;XMStoreFloat3(&o,XMVector3TransformCoord(XMLoadFloat3(reinterpret_cast<const XMFLOAT3*>(origin)),inv));
    XMStoreFloat3(&d,XMVector3TransformNormal(XMLoadFloat3(reinterpret_cast<const XMFLOAT3*>(direction)),inv));
    const float ov[]{o.x,o.y,o.z},dv[]{d.x,d.y,d.z},lo[]{low.x,low.y,low.z},hi[]{high.x,high.y,high.z};
    float first=0,last=nearest;
    for(int i=0;i<3;++i){
        if(std::abs(dv[i])<1e-8f){if(ov[i]<lo[i]||ov[i]>hi[i])return false;continue;}
        float a=(lo[i]-ov[i])/dv[i],b=(hi[i]-ov[i])/dv[i];if(a>b)std::swap(a,b);
        first=(std::max)(first,a);last=(std::min)(last,b);if(first>last)return false;
    }
    // 部屋のようにCameraを包む境界はRayの出口を使い 室内の人物を先に選べるようにする
    if(first<=0)first=last;
    if(first>=nearest)return false;nearest=first;return true;
}
}
