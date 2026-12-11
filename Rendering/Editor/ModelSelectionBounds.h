#pragma once
#include <DirectXMath.h>
#include <vector>
#include <cstring>
#include <limits>
#include <algorithm>

// クリック時だけCPUで骨の変形を評価する元のPOSITIONの箱では 横向きで格納された人物を選べない
// GPU描画・物理Colliderは変更せず Editor選択専用の位置とウェイトだけを保持する
class model_selection_bounds {
    struct vertex {DirectX::XMFLOAT3 position{};unsigned joints[4]{};float weights[4]{1,0,0,0};};
    std::vector<std::vector<vertex>> meshes_;
    template<class Source> static float value(const Source& src,int accessor,size_t index,int component) {
        const auto& a=src.accessors.at(accessor);if(a.bufferView<0)return 0;
        const auto& v=src.bufferViews.at(a.bufferView);const auto& b=src.buffers.at(v.buffer).data;
        const size_t bytes=a.componentType==5126||a.componentType==5125?4:a.componentType==5123?2:1;
        const size_t offset=v.byteOffset+a.byteOffset+index*a.ByteStride(v)+component*bytes;
        if(offset+bytes>b.size())return 0;
        if(a.componentType==5126){float f;std::memcpy(&f,b.data()+offset,4);return f;}
        unsigned u=0;std::memcpy(&u,b.data()+offset,bytes);
        return a.normalized?float(u)/(bytes==1?255.f:65535.f):float(u);
    }
public:
    template<class Source> void load(const Source& src) {
        meshes_.clear();meshes_.resize(src.meshes.size());
        for(size_t m=0;m<src.meshes.size();++m)for(const auto& primitive:src.meshes[m].primitives){
            auto pos=primitive.attributes.find("POSITION");if(pos==primitive.attributes.end())continue;
            auto joints=primitive.attributes.find("JOINTS_0"),weights=primitive.attributes.find("WEIGHTS_0");
            for(size_t i=0;i<src.accessors.at(pos->second).count;++i){
                vertex v;v.position={value(src,pos->second,i,0),value(src,pos->second,i,1),value(src,pos->second,i,2)};
                if(joints!=primitive.attributes.end() && weights!=primitive.attributes.end())for(int c=0;c<4;++c){v.joints[c]=unsigned(value(src,joints->second,i,c));v.weights[c]=value(src,weights->second,i,c);}
                meshes_[m].push_back(v);
            }
        }
    }
    template<class Nodes,class Skins> bool evaluate(const Nodes& nodes,const Skins& skins,DirectX::XMFLOAT3& low,DirectX::XMFLOAT3& high) const {
        using namespace DirectX;bool found=false;
        for(const auto& node:nodes){
            if(node.mesh<0 || size_t(node.mesh)>=meshes_.size())continue;
            std::vector<XMFLOAT4X4> matrices;
            if(node.skin>=0 && size_t(node.skin)<skins.size()){
                const auto& skin=skins[node.skin];matrices.resize(skin.joints.size());
                for(size_t j=0;j<skin.joints.size();++j){auto matrix=XMMatrixIdentity();
                    if(skin.joints[j]>=0 && size_t(skin.joints[j])<nodes.size() && j<skin.inverse_bind_matrices.size())matrix=XMLoadFloat4x4(&skin.inverse_bind_matrices[j])*XMLoadFloat4x4(&nodes[skin.joints[j]].global_transform);
                    XMStoreFloat4x4(&matrices[j],matrix);
                }
            }
            for(const auto& vertex:meshes_[node.mesh]){
                const auto p=XMLoadFloat3(&vertex.position);auto point=XMVectorZero();
                if(matrices.empty())point=XMVector3TransformCoord(p,XMLoadFloat4x4(&node.global_transform));
                else for(int c=0;c<4;++c)if(vertex.joints[c]<matrices.size())point+=XMVector3TransformCoord(p,XMLoadFloat4x4(&matrices[vertex.joints[c]]))*vertex.weights[c];
                XMFLOAT3 q;XMStoreFloat3(&q,point);if(!found){low=high=q;found=true;}
                low={ (std::min)(low.x,q.x),(std::min)(low.y,q.y),(std::min)(low.z,q.z)};
                high={(std::max)(high.x,q.x),(std::max)(high.y,q.y),(std::max)(high.z,q.z)};
            }
        }
        return found;
    }
};
