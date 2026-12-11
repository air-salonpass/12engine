#pragma once
#include <DirectXCollision.h>
#include <array>
#include <vector>

// COLLIDER_MESH 静止モデルから生成して共有する 三角形はEntityのローカル空間
struct collider_mesh_geometry
{
    std::vector<std::array<DirectX::XMFLOAT3, 3>> faces;
    DirectX::BoundingBox bounds;
};
