// 設定の往復・複製・時間更新と、実D3D12描画・深度・失敗時保持を検証する。
#include "../../Rendering/DirectX12/CombatVfxRenderer.h"
#include "../../Rendering/DirectX12/SceneRenderTarget.h"
#include "../../Rendering/Effects/CombatVfxSerialization.h"
#include <DirectXPackedVector.h>
#include <d3d12sdklayers.h>
#include <fstream>
#include <future>
#include "../../Rendering/Threading/AtomicJobWorker.h"
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace DirectX;
using Microsoft::WRL::ComPtr;
void require(bool test,const char* message) { if(!test) throw std::runtime_error(message); }
void check(HRESULT hr) { require(SUCCEEDED(hr),"D3D12 call failed"); }
int main()
try {
    for (int i=0;i<64;++i) {
        atomic_job_worker worker;
        std::promise<void> done; auto ready=done.get_future();
        require(worker.submit([&] { done.set_value(); }),"worker submit");
        require(ready.wait_for(std::chrono::seconds(2))==std::future_status::ready,"worker startup");
        worker.stop(); worker.stop();
    }
    combat_vfx_emitter_component e;
    e.lifetime=.7f; e.seed=271; e.kind=18; e.age=.4f; e.playing=false;
    auto restored=load_combat_vfx(save_combat_vfx(e));
    require(restored.seed==271 && restored.kind==18 && restored.lifetime==.7f && restored.age==0 && restored.playing,"settings roundtrip/reset");
    restored.loop=false; combat_vfx_system::advance(restored,1.0f);
    require(restored.age==restored.lifetime && !restored.playing,"oneshot end");
    restored.age=.6f; restored.playing=true; restored.loop=true;
    combat_vfx_system::advance(restored,.3f);
    require(std::abs(restored.age-.2f)<.0001f,"loop remainder");
    const float age=restored.age; combat_vfx_system::advance(restored,0);
    require(restored.age==age,"pause");
    restored.lifetime=std::numeric_limits<float>::quiet_NaN(); restored.intensity=std::numeric_limits<float>::infinity();
    combat_vfx_system::sanitize(restored);
    require(std::isfinite(restored.lifetime) && std::isfinite(restored.intensity),"invalid settings");
    scene_registry scene;
    auto id=scene.create_entity("Vfx"); scene.add_transform(id); scene.add<combat_vfx_emitter_component>(id)=e;
    auto copy=scene.duplicate(id); auto snapshot=scene;
    scene.get<combat_vfx_emitter_component>(id)->seed=0;
    require(scene.get<combat_vfx_emitter_component>(copy)->seed==271 && snapshot.get<combat_vfx_emitter_component>(id)->seed==271,"duplicate/snapshot independence");

    auto device=std::make_shared<directx12_device>(); require(device->initialize(true),"device");
    ComPtr<ID3D12InfoQueue> info; device->get()->QueryInterface(IID_PPV_ARGS(&info));
    combat_vfx_renderer12 renderer;
    require(renderer.initialize(device) && renderer.available(),renderer.status().c_str());
    const auto source=combat_vfx_renderer12::read_shader();
    scene_render_target12 target;
    constexpr UINT tile=128, columns=19, rows=4, width=columns*tile, height=rows*tile;
    require(target.initialize(device,width,height),"target");
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> commands;
    check(device->get()->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator)));
    check(device->get()->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(&commands)));
    check(commands->Close());
    const auto desc=target.color()->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{}; UINT64 bytes=0;
    device->get()->GetCopyableFootprints(&desc,0,1,0,&footprint,nullptr,nullptr,&bytes);
    D3D12_HEAP_PROPERTIES heap{}; heap.Type=D3D12_HEAP_TYPE_READBACK; heap.CreationNodeMask=heap.VisibleNodeMask=1;
    D3D12_RESOURCE_DESC buffer{}; buffer.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER; buffer.Width=bytes;
    buffer.Height=1; buffer.DepthOrArraySize=1; buffer.MipLevels=1; buffer.SampleDesc.Count=1; buffer.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ComPtr<ID3D12Resource> readback;
    check(device->get()->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&buffer,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&readback)));
    auto capture=[&](bool occluded,bool expired,bool overflow) {
        device->wait_idle(); check(allocator->Reset()); check(commands->Reset(allocator.Get(),nullptr));
        renderer.begin_frame(0);
        const float clear[]{.008f,.012f,.02f,1}; target.begin(commands.Get(),clear);
        const auto rtv=target.rtv(),dsv=target.dsv(); commands->OMSetRenderTargets(1,&rtv,FALSE,&dsv);
        if(occluded) commands->ClearDepthStencilView(dsv,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
        XMFLOAT4X4 view,projection; XMStoreFloat4x4(&view,XMMatrixIdentity());
        XMStoreFloat4x4(&projection,XMMatrixOrthographicLH(2,2,.1f,10));
        const float times[]{.08f,.26f,.5f,.8f};
        transform_component tr; tr.position[2]=2;
        for(UINT row=0;row<rows;++row) for(UINT col=0;col<columns;++col) {
            D3D12_VIEWPORT vp{float(col*tile),float(row*tile),float(tile),float(tile),0,1};
            commands->RSSetViewports(1,&vp);
            combat_vfx_emitter_component fx; fx.kind=int(col); fx.lifetime=1; fx.age=expired?1:times[row];
            fx.size[0]=fx.size[1]=1.9f; fx.seed=31;
            if(col==2||col==3||col==4||col==7||col==8||col==9||col==11||col==18) { fx.tint[0]=.15f; fx.tint[1]=.65f; fx.tint[2]=1; }
            if(col>=13&&col<=17) { fx.tint[0]=.65f; fx.tint[1]=.08f; fx.tint[2]=1; }
            if(col==10) {fx.tint[0]=.05f; fx.tint[1]=1; fx.tint[2]=.16f;}
            renderer.render(commands.Get(),tr,fx,view,projection);
        }
        if(overflow) {
            combat_vfx_emitter_component fx; fx.age=.1f;
            for(UINT i=0;i<combat_vfx_renderer12::max_draws_per_frame;++i) renderer.render(commands.Get(),tr,fx,view,projection);
            require(renderer.dropped()==columns*rows,"bounded draw queue");
        }
        target.end(commands.Get());
        D3D12_RESOURCE_BARRIER barrier{}; barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition.pResource=target.color(); barrier.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        barrier.Transition.StateBefore=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE; barrier.Transition.StateAfter=D3D12_RESOURCE_STATE_COPY_SOURCE;
        commands->ResourceBarrier(1,&barrier);
        D3D12_TEXTURE_COPY_LOCATION from{}; from.pResource=target.color(); from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        D3D12_TEXTURE_COPY_LOCATION to{}; to.pResource=readback.Get(); to.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; to.PlacedFootprint=footprint;
        commands->CopyTextureRegion(&to,0,0,0,&from,nullptr);
        std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter); commands->ResourceBarrier(1,&barrier);
        check(commands->Close()); ID3D12CommandList* lists[]{commands.Get()};
        require(device->graphics_queue().wait(device->graphics_queue().execute(lists,1)),"queue wait");
        void* memory=nullptr; D3D12_RANGE range{0,size_t(bytes)}; check(readback->Map(0,&range,&memory));
        std::vector<std::uint16_t> pixels(size_t(width)*height*4);
        for(UINT y=0;y<height;++y) std::memcpy(pixels.data()+size_t(y)*width*4,static_cast<const char*>(memory)+footprint.Offset+size_t(y)*footprint.Footprint.RowPitch,size_t(width)*8);
        D3D12_RANGE no_write{0,0}; readback->Unmap(0,&no_write);
        return pixels;
    };
    const auto baseline=capture(false,false,false);
    std::string diagnostics;
    require(!renderer.reload_shader(source+"\ninvalid shader syntax;",diagnostics) && !diagnostics.empty(),"reject syntax error");
    require(capture(false,false,false)==baseline,"failed reload preserves actual pixels");
    require(renderer.reload_shader(source,diagnostics),"restore valid shader");
    require(capture(false,false,false)==baseline,"same inputs same pixels after reload");
    const auto hidden=capture(true,false,false),expired=capture(false,true,false);
    require(hidden==expired,"depth occlusion / lifetime end");
    for(UINT row=0;row<rows;++row) for(UINT col=0;col<columns;++col) {
        unsigned active=0;
        for(UINT y=row*tile;y<(row+1)*tile;++y) for(UINT x=col*tile;x<(col+1)*tile;++x) {
            size_t i=(size_t(y)*width+x)*4;
            float signal=0;
            for(UINT c=0;c<3;++c) {
                float value=PackedVector::XMConvertHalfToFloat(baseline[i+c]);
                require(std::isfinite(value) && value>=0 && value<16,"finite bounded HDR");
                signal+=value-PackedVector::XMConvertHalfToFloat(hidden[i+c]);
            }
            if(signal>.035f) ++active;
        }
        require(active>0 && active<tile*tile*0.6f,"visible localized shape");
    }
    capture(false,false,true);
    std::ofstream image("../Build/CombatVfx/Atlas.ppm",std::ios::binary);
    image<<"P6\n"<<width<<" "<<height<<"\n255\n";
    for(size_t i=0;i<baseline.size();i+=4) for(size_t c=0;c<3;++c) {
        float value=PackedVector::XMConvertHalfToFloat(baseline[i+c]);
        unsigned char byte=static_cast<unsigned char>(std::pow(value/(1+value),1/2.2f)*255);
        image.write(reinterpret_cast<char*>(&byte),1);
    }
    if(info) for(UINT64 i=0;i<info->GetNumStoredMessages();++i) {
        SIZE_T length=0; info->GetMessage(i,nullptr,&length); std::vector<char> buffer(length);
        auto* message=reinterpret_cast<D3D12_MESSAGE*>(buffer.data()); info->GetMessage(i,message,&length);
        if(message->Severity==D3D12_MESSAGE_SEVERITY_ERROR || message->Severity==D3D12_MESSAGE_SEVERITY_CORRUPTION) {
            std::cerr<<message->pDescription; throw std::runtime_error("GPU validation");
        }
    }
    std::cout<<"PASS: settings, duplicate/snapshot, time, 19 kinds x 4 ages, depth, expiry, reload retention, draw limit, GPU validation\n";
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<"\n"; return 1; }
