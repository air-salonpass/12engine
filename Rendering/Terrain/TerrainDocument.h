#pragma once
#include "../tinygltf-release/json.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <vector>

// 単一の高さ場。編集データ・描画メッシュ・接地判定が同じ高さを使う。
// 洞窟や張り出しは高さ場では作れない。原点中心、XZ幅size、Yは実寸m。
struct terrain_document
{
    bool enabled=false;
    bool grass=false;
    int resolution=33;
    float size=32;
    std::vector<float> heights=std::vector<float>(33*33,0);
    float color[3]{.25f,.37f,.14f};
    float grass_height=.65f;
    std::vector<std::array<float,3>> ground_paint;
    std::vector<float> grass_paint;
    static constexpr float height_limit=128.f;
    void reset(int n=33) {resolution=(std::clamp)(n,3,65);heights.assign(size_t(resolution)*resolution,0);ground_paint.clear();grass_paint.clear();enabled=true;}
    bool valid() const {return resolution>=3 && resolution<=65 && heights.size()==size_t(resolution)*resolution && std::isfinite(size) && size>=1 && size<=1024;}
    bool same_surface(const terrain_document& other) const {
        return enabled==other.enabled && grass==other.grass && resolution==other.resolution && size==other.size &&
            grass_height==other.grass_height && std::equal(color,color+3,other.color) &&
            heights==other.heights && ground_paint==other.ground_paint && grass_paint==other.grass_paint;
    }
    float at(int x,int z) const {return heights[size_t((std::clamp)(z,0,resolution-1))*resolution+(std::clamp)(x,0,resolution-1)];}
    bool sample(float x,float z,float& y) const {
        if(!enabled || !valid() || x< -size*.5f || z< -size*.5f || x>size*.5f || z>size*.5f) return false;
        float u=(x/size+.5f)*(resolution-1),v=(z/size+.5f)*(resolution-1);
        int a=(std::min)(int(u),resolution-2),b=(std::min)(int(v),resolution-2);float fx=u-a,fz=v-b;
        // A-C-B / B-C-Dの描画と同じ対角線で補間し、見えている斜面と接地を一致させる。
        y=fx+fz<=1?at(a,b)+(at(a+1,b)-at(a,b))*fx+(at(a,b+1)-at(a,b))*fz:
            at(a+1,b+1)+(at(a,b+1)-at(a+1,b+1))*(1-fx)+(at(a+1,b)-at(a+1,b+1))*(1-fz);
        return true;
    }
    // TERRAIN_PAINT 色と草丈を高さから分離して同じ格子に保存する
    // 草の根元では周りの四点から補間して格子の境目をなじませる
    static float blend(float a,float b,float weight) {return a+(b-a)*weight;}
    float grass_height_at(float x,float z) const {
        if(grass_paint.empty()) return grass_height;
        const float u=(std::clamp)((x/size+.5f)*(resolution-1),0.f,float(resolution-1));
        const float v=(std::clamp)((z/size+.5f)*(resolution-1),0.f,float(resolution-1));
        const int a=(std::min)(int(u),resolution-2), b=(std::min)(int(v),resolution-2);
        const size_t i=size_t(b)*resolution+a;
        return blend(blend(grass_paint[i],grass_paint[i+1],u-a),
            blend(grass_paint[i+resolution],grass_paint[i+resolution+1],u-a),v-b);
    }
    void brush(float x,float z,float radius,float strength,int mode,float level,float dt,const float* tint=nullptr,float blade_height=0,bool grass_with_color=false) {
        if(!valid() || radius<=0 || !std::isfinite(dt)) return;
        if(mode==4 && tint && ground_paint.empty()) ground_paint.assign(heights.size(),{color[0],color[1],color[2]});
        // TERRAIN_PAINT 色と草丈を同じ範囲へ同じ強さで反映する
        const bool plant=mode==5 || (mode==4 && grass_with_color);
        if(plant && grass_paint.empty()) grass_paint.assign(heights.size(),grass_height);
        if(plant && blade_height>0) grass=true;
        const auto old=mode==3?heights:std::vector<float>{};
        for(int j=0;j<resolution;++j) for(int i=0;i<resolution;++i) {
            float wx=(float(i)/(resolution-1)-.5f)*size,wz=(float(j)/(resolution-1)-.5f)*size;
            float weight=(std::max)(0.0f,1-std::hypot(wx-x,wz-z)/radius);weight=weight*weight*(3-2*weight);
            const size_t index=size_t(j)*resolution+i;
            const float mix=(std::clamp)(strength*dt*weight,0.f,1.f);
            if(mode==4 && tint) for(int channel=0;channel<3;++channel)
                ground_paint[index][channel]=blend(ground_paint[index][channel],tint[channel],mix);
            if(plant) grass_paint[index]=blend(grass_paint[index],blade_height,mix);
            auto& h=heights[index];
            if(mode==0) h+=strength*dt*weight;
            if(mode==1) h-=strength*dt*weight;
            if(mode==2) h+=(level-h)*(std::min)(1.0f,strength*dt*weight);
            if(mode==3) {
                float sum=0;int count=0;
                for(int dz=-1;dz<=1;++dz) for(int dx=-1;dx<=1;++dx) {
                    sum+=old[size_t((std::clamp)(j+dz,0,resolution-1))*resolution+(std::clamp)(i+dx,0,resolution-1)];++count;
                }
                h+=(sum/count-h)*(std::min)(1.0f,strength*dt*weight);
            }
            h=(std::clamp)(h,-height_limit,height_limit);
        }
    }
    nlohmann::json save() const {return {{"format","EngineTerrain"},{"version",1},{"enabled",enabled},{"grass",grass},{"grass_height",grass_height},{"grass_paint",grass_paint},{"ground_paint",ground_paint},{"resolution",resolution},{"size",size},{"heights",heights},{"color",{color[0],color[1],color[2]}}};}
    static terrain_document load(const nlohmann::json& j) {
        terrain_document d;d.enabled=j.value("enabled",false);d.grass=j.value("grass",false);d.resolution=j.value("resolution",33);d.size=j.value("size",32.0f);
        d.heights=j.value("heights",std::vector<float>{});
        if(!d.valid()) throw std::runtime_error("Invalid terrain dimensions");
        for(float& h:d.heights) {if(!std::isfinite(h)) throw std::runtime_error("Invalid terrain height");h=(std::clamp)(h,-height_limit,height_limit);}
        if(j.contains("color") && j["color"].is_array()) for(size_t i=0;i<3 && i<j["color"].size();++i) d.color[i]=(std::clamp)(j["color"][i].get<float>(),0.0f,1.0f);
        d.grass_height=(std::clamp)(j.value("grass_height",.65f),0.f,3.f);
        d.grass_paint=j.value("grass_paint",std::vector<float>{});
        d.ground_paint=j.value("ground_paint",std::vector<std::array<float,3>>{});
        if(!d.grass_paint.empty() && d.grass_paint.size()!=d.heights.size()) throw std::runtime_error("Invalid grass paint dimensions");
        if(!d.ground_paint.empty() && d.ground_paint.size()!=d.heights.size()) throw std::runtime_error("Invalid ground paint dimensions");
        for(float& h:d.grass_paint) h=(std::clamp)(h,0.f,3.f);
        for(auto& tint:d.ground_paint) for(float& channel:tint) channel=(std::clamp)(channel,0.f,1.f);
        return d;
    }
    // 選択・地面配置に使う実三角形とのRay交差。地形Layerは0を使う。
    bool raycast(const float* origin,const float* direction,float& distance,float* point) const {
        if(!enabled || !valid()) return false;
        bool found=false;const float step=size/(resolution-1);
        auto vertex=[&](int x,int z){return std::array<float,3>{x*step-size*.5f,at(x,z),z*step-size*.5f};};
        auto cross=[](const auto& a,const auto& b){return std::array<float,3>{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};};
        auto dot=[](const auto& a,const auto& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
        auto subtract=[](const auto& a,const auto& b){return std::array<float,3>{a[0]-b[0],a[1]-b[1],a[2]-b[2]};};
        for(int z=0;z<resolution-1;++z)for(int x=0;x<resolution-1;++x) {
            const auto a=vertex(x,z),b=vertex(x+1,z),c=vertex(x,z+1),d=vertex(x+1,z+1);
            const std::array<std::array<float,3>,3> triangles[2]{{a,c,b},{b,c,d}};
            for(const auto& tri:triangles) {
                auto e1=subtract(tri[1],tri[0]),e2=subtract(tri[2],tri[0]),p=cross(direction,e2);float det=dot(e1,p);
                if(std::abs(det)<1e-7f)continue;
                auto t=subtract(origin,tri[0]);float u=dot(t,p)/det;if(u<0||u>1)continue;
                auto q=cross(t,e1);float v=dot(direction,q)/det;if(v<0||u+v>1)continue;
                float hit=dot(e2,q)/det;if(hit<0||hit>=distance)continue;
                distance=hit;found=true;
            }
        }
        if(found)for(int i=0;i<3;++i)point[i]=origin[i]+direction[i]*distance;
        return found;
    }
    // TERRAIN_PUDDLES 四方向の縁に囲まれた低い点を探す
    // 斜面の途中は一方向へ流れるので水たまりの候補から外す
    float puddle_depth(int x,int z) const {
        if(x<=0 || z<=0 || x>=resolution-1 || z>=resolution-1) return 0.f;
        const float rim=(std::min)({at(x-1,z),at(x+1,z),at(x,z-1),at(x,z+1)});
        const float depth=rim-at(x,z);
        return depth>=.12f ? (std::min)(depth,.40f) : 0.f;
    }
    void export_gltf(const std::string& filename) const {
        if(!valid()) throw std::runtime_error("Invalid terrain");
        std::vector<float> vertices; std::vector<std::uint32_t> indices;
        std::vector<float> puddle_uv;
        puddle_uv.reserve(heights.size()*2);
        const float step=size/(resolution-1);
        float low=height_limit,high=-height_limit;
        for(int z=0;z<resolution;++z)for(int x=0;x<resolution;++x) {
            const float h=at(x,z);low=(std::min)(low,h);high=(std::max)(high,h);
            float nx=at(x-1,z)-at(x+1,z),ny=2*step,nz=at(x,z-1)-at(x,z+1);float length=std::sqrt(nx*nx+ny*ny+nz*nz);
            const auto tint=ground_paint.empty()?std::array<float,3>{color[0],color[1],color[2]}:ground_paint[size_t(z)*resolution+x];
            vertices.insert(vertices.end(),{x*step-size*.5f,h,z*step-size*.5f,nx/length,ny/length,nz/length,tint[0],tint[1],tint[2]});
            puddle_uv.insert(puddle_uv.end(),{puddle_depth(x,z),0.f});
            if(x<resolution-1 && z<resolution-1){uint32_t a=z*resolution+x,b=a+1,c=a+resolution,d=c+1;indices.insert(indices.end(),{a,c,b,b,c,d});}
        }
        // TERRAIN_GRASS 高さ場に草の根を合わせ 傾斜と群生によって草の無い場所を残す
        const size_t ground_float_count = vertices.size(), ground_index_count = indices.size();
        if (grass && enabled) {
            uint32_t rng = 0x4f27b3u;
            const auto random = [&]() {
                rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                return float(rng >> 8) / 16777216.f;
            };
            // 近くの草地に葉を重ね 遠い斜面には少ない数を分ける
            const int clusters = int((std::clamp)(size * size * .18f, 250.f, 12500.f));
            for (int i = 0; i < clusters; ++i) {
                const float region = (i % 3 == 0) ? size : (std::min)(size, 280.f);
                const float spread_x = (i % 3 == 0) ? region : (std::min)(region, 170.f);
                const float x = (random() - .5f) * spread_x, z = (random() - .5f) * region;
                const float patch = std::sin(x*.087f + std::sin(z*.12f)) + std::cos(z*.069f-x*.035f);

                for (int blade = 0; blade < 4; ++blade) {
                    const float px=x+(random()-.5f)*2.4f, pz=z+(random()-.5f)*2.4f;
                    float y, sx, sz;
                    if (!sample(px,pz,y) || !sample(px+.5f,pz,sx) || !sample(px,pz+.5f,sz)) continue;
                    if (std::abs(sx-y)+std::abs(sz-y) > .39f) continue;
                    const float angle=random()*6.283185f;
                    const float h=grass_height_at(px,pz)*(.60f+random()*.69f+patch*.10f);
                    if(h<.035f) continue;
                    // TERRAIN_GRASS 根元は立てて 中腹から先端へ少しずつ倒す
                    // 幅は先端に向けて細くし 葉ごとに曲がり方を変える
                    const float ux=std::cos(angle), uz=std::sin(angle);
                    const float width=.044f+h*.077f;
                    const float bend=h*(.28f+random()*.66f);
                    const uint32_t v=uint32_t((vertices.size()-ground_float_count)/9);
                    for(int segment=0;segment<3;++segment) {
                        const float t=float(segment)/3;
                        const float offset=bend*t*t;
                        const float across=width*(1.f-t*.82f);
                        const float gx=px+uz*offset, gz=pz-ux*offset;
                        const float yy=y-.035f+h*t*(1.16f-.16f*t);
                        const float shade=.43f+.56f*t;
                        vertices.insert(vertices.end(),{gx-ux*across,yy,gz-uz*across,0,1,0,shade*.86f,shade,shade*.69f,
                            gx+ux*across,yy,gz+uz*across,0,1,0,shade*.86f,shade,shade*.69f});
                    }
                    vertices.insert(vertices.end(),{px+uz*bend,y+h,pz-ux*bend,0,1,0,1,.98f,.67f});
                    indices.insert(indices.end(),{v,v+1,v+2,v+1,v+3,v+2,
                        v+2,v+3,v+4,v+3,v+5,v+4,v+4,v+5,v+6});
                }
            }
        }
        const size_t puddle_offset=(vertices.size()+indices.size())*4;
        std::vector<unsigned char> bytes(puddle_offset+puddle_uv.size()*4);
        std::memcpy(bytes.data(),vertices.data(),vertices.size()*4);std::memcpy(bytes.data()+vertices.size()*4,indices.data(),indices.size()*4);
        std::memcpy(bytes.data()+puddle_offset,puddle_uv.data(),puddle_uv.size()*4);
        const char* alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";std::string encoded;
        for(size_t i=0;i<bytes.size();i+=3){uint32_t n=uint32_t(bytes[i])<<16;if(i+1<bytes.size())n|=uint32_t(bytes[i+1])<<8;if(i+2<bytes.size())n|=bytes[i+2];encoded+=alphabet[(n>>18)&63];encoded+=alphabet[(n>>12)&63];encoded+=i+1<bytes.size()?alphabet[(n>>6)&63]:'=';encoded+=i+2<bytes.size()?alphabet[n&63]:'=';}
        using j=nlohmann::json;
        j gltf={{"asset",{{"version","2.0"}}},{"scene",0},{"scenes",j::array({{{"nodes",{0}}}})},
            {"nodes",j::array({{{"mesh",0}}})},{"buffers",j::array({{{"byteLength",bytes.size()},{"uri","data:application/octet-stream;base64,"+encoded}}})},
            {"bufferViews",j::array({{{"buffer",0},{"byteOffset",0},{"byteLength",vertices.size()*4},{"byteStride",36},{"target",34962}},{{"buffer",0},{"byteOffset",vertices.size()*4},{"byteLength",indices.size()*4},{"target",34963}}})},
            {"accessors",j::array({{{"bufferView",0},{"byteOffset",0},{"componentType",5126},{"count",resolution*resolution},{"type","VEC3"},{"min",{-size*.5f,low,-size*.5f}},{"max",{size*.5f,high,size*.5f}}},{{"bufferView",0},{"byteOffset",12},{"componentType",5126},{"count",resolution*resolution},{"type","VEC3"}},{{"bufferView",1},{"componentType",5125},{"count",ground_index_count},{"type","SCALAR"}}})},
            {"materials",j::array({{{"doubleSided",true},{"extras",{{"jisaku_meadow",grass},{"jisaku_terrain",true}}},{"pbrMetallicRoughness",{{"baseColorFactor",{1,1,1,1}},{"roughnessFactor",.92f},{"metallicFactor",0}}}}})},
            {"meshes",j::array({{{"primitives",j::array({{{"attributes",{{"POSITION",0},{"NORMAL",1}}},{"indices",2},{"material",0}}})}}})}};
        gltf["accessors"].push_back({{"bufferView",0},{"byteOffset",24},{"componentType",5126},
            {"count",resolution*resolution},{"type","VEC3"}});
        gltf["meshes"][0]["primitives"][0]["attributes"]["COLOR_0"]=3;
        if (indices.size() > ground_index_count) {
            const size_t count = (vertices.size() - ground_float_count) / 9;
            gltf["accessors"].push_back({{"bufferView",0},{"byteOffset",ground_float_count*4},{"componentType",5126},
                {"count",count},{"type","VEC3"},{"min",{-size*.5f-5.f,-height_limit-1.f,-size*.5f-5.f}},{"max",{size*.5f+5.f,height_limit+5.f,size*.5f+5.f}}});
            gltf["accessors"].push_back({{"bufferView",0},{"byteOffset",ground_float_count*4+12},{"componentType",5126},
                {"count",count},{"type","VEC3"}});
            gltf["accessors"].push_back({{"bufferView",1},{"byteOffset",ground_index_count*4},{"componentType",5125},
                {"count",indices.size()-ground_index_count},{"type","SCALAR"}});
            gltf["accessors"].push_back({{"bufferView",0},{"byteOffset",ground_float_count*4+24},{"componentType",5126},{"count",count},{"type","VEC3"}});
            gltf["materials"].push_back({{"doubleSided",true},{"extras",{{"jisaku_grass",true}}},
                {"pbrMetallicRoughness",{{"baseColorFactor",{.32f,.47f,.12f,1}},{"metallicFactor",0},{"roughnessFactor",1}}}});
            gltf["meshes"][0]["primitives"].push_back({{"attributes",{{"POSITION",4},{"NORMAL",5},{"COLOR_0",7}}},{"indices",6},{"material",1}});
        }
        // 地形には画像が無いので TEXCOORD_0 の先頭へ窪みの深さを渡す
        gltf["bufferViews"].push_back({{"buffer",0},{"byteOffset",puddle_offset},{"byteLength",puddle_uv.size()*4},{"target",34962}});
        gltf["meshes"][0]["primitives"][0]["attributes"]["TEXCOORD_0"]=gltf["accessors"].size();
        gltf["accessors"].push_back({{"bufferView",2},{"componentType",5126},{"count",heights.size()},{"type","VEC2"}});
        std::ofstream file(filename,std::ios::binary);if(!file)throw std::runtime_error("Cannot write terrain mesh");file<<gltf.dump();
    }
};
