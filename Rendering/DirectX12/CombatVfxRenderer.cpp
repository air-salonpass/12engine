#include "CombatVfxRenderer.h"
#include "../Systems/CombatVfxSystem.h"
#include <d3dcompiler.h>
#include <cstring>
#include <fstream>
#include <iterator>
#pragma comment(lib,"d3dcompiler.lib")
using Microsoft::WRL::ComPtr;
using namespace DirectX;
namespace {
const char* wrapper=R"(
cbuffer VfxConstants:register(b0) {
 row_major float4x4 viewProjection;
 float4 centerProgress; float4 rightKind; float4 upSeed; float4 tintIntensity;
};
struct VfxOutput { float4 position:SV_POSITION; float2 uv:TEXCOORD0; };
VfxOutput VSMain(uint id:SV_VertexID) {
 const float2 corners[6]={float2(0,0),float2(1,0),float2(0,1),float2(0,1),float2(1,0),float2(1,1)};
 float2 uv=corners[id];
 float3 world=centerProgress.xyz+rightKind.xyz*(uv.x-0.5)+upSeed.xyz*(0.5-uv.y);
 VfxOutput o; o.position=mul(float4(world,1),viewProjection); o.uv=uv; return o;
}
float4 PSMain(VfxOutput input):SV_TARGET {
 float4 result=EvaluateCombatVfx(input.uv,centerProgress.w,rightKind.w,upSeed.w,tintIntensity.rgb);
 result.rgb*=tintIntensity.a;
 return result;
}
)";
}
std::string combat_vfx_renderer12::read_shader()
{
    std::ifstream file("Effects/ProceduralCombatVfx.hlsli",std::ios::binary);
    return file ? std::string(std::istreambuf_iterator<char>(file),{}) : std::string{};
}
bool combat_vfx_renderer12::initialize(std::shared_ptr<directx12_device> device)
{
    device_=std::move(device);
    if (!device_) return false;
    D3D12_ROOT_PARAMETER param{};
    param.ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;
    param.ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL;
    D3D12_ROOT_SIGNATURE_DESC root{};
    root.NumParameters=1; root.pParameters=&param;
    ComPtr<ID3DBlob> serialized, errors;
    if (FAILED(D3D12SerializeRootSignature(&root,D3D_ROOT_SIGNATURE_VERSION_1,&serialized,&errors)) ||
        FAILED(device_->get()->CreateRootSignature(0,serialized->GetBufferPointer(),serialized->GetBufferSize(),IID_PPV_ARGS(&root_)))) return false;
    D3D12_HEAP_PROPERTIES heap{}; heap.Type=D3D12_HEAP_TYPE_UPLOAD; heap.CreationNodeMask=heap.VisibleNodeMask=1;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width=UINT64(256)*max_draws_per_frame*directx12_renderer::frame_count;
    desc.Height=1; desc.DepthOrArraySize=1; desc.MipLevels=1;
    desc.SampleDesc.Count=1; desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->get()->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,
        D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&upload_)))) return false;
    D3D12_RANGE read{0,0};
    if (FAILED(upload_->Map(0,&read,reinterpret_cast<void**>(&mapped_)))) return false;
    // シェーダー欠損だけならEditorは起動し、状態欄で原因を知らせて再読込みを待つ。
    std::string diagnostics;
    reload_shader(read_shader(),diagnostics);
    return true;
}
bool combat_vfx_renderer12::reload_shader(const std::string& source, std::string& diagnostics)
{
    diagnostics.clear();
    if (source.empty()) { status_=u8"VFXシェーダーがありません。Effectsフォルダーを確認してください。"; diagnostics=status_; return false; }
    const std::string shader=source+"\n"+wrapper;
    ComPtr<ID3DBlob> vs,ps,errors;
    auto compile=[&](const char* entry,const char* target,ComPtr<ID3DBlob>& code) {
        const HRESULT hr=D3DCompile(shader.data(),shader.size(),"ProceduralCombatVfx.hlsli",nullptr,nullptr,
            entry,target,D3DCOMPILE_ENABLE_STRICTNESS,0,&code,errors.ReleaseAndGetAddressOf());
        if (errors) diagnostics.append(static_cast<const char*>(errors->GetBufferPointer()),errors->GetBufferSize());
        return SUCCEEDED(hr);
    };
    if (!compile("VSMain","vs_5_0",vs) || !compile("PSMain","ps_5_0",ps)) {
        status_=std::string(u8"VFX反映失敗。直前の描画を維持します。\n")+diagnostics; return false;
    }
    D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
    p.pRootSignature=root_.Get(); p.VS={vs->GetBufferPointer(),vs->GetBufferSize()}; p.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
    p.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    p.NumRenderTargets=1; p.RTVFormats[0]=DXGI_FORMAT_R16G16B16A16_FLOAT;
    p.DSVFormat=directx12_renderer::depth_format;
    p.SampleDesc.Count=1; p.SampleMask=UINT_MAX;
    p.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID; p.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;
    p.RasterizerState.DepthClipEnable=TRUE;
    auto& b=p.BlendState.RenderTarget[0];
    b.BlendEnable=TRUE; b.SrcBlend=D3D12_BLEND_SRC_ALPHA; b.DestBlend=D3D12_BLEND_ONE; b.BlendOp=D3D12_BLEND_OP_ADD;
    b.SrcBlendAlpha=D3D12_BLEND_ZERO; b.DestBlendAlpha=D3D12_BLEND_ONE; b.BlendOpAlpha=D3D12_BLEND_OP_ADD;
    b.RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_RED|D3D12_COLOR_WRITE_ENABLE_GREEN|D3D12_COLOR_WRITE_ENABLE_BLUE;
    p.DepthStencilState.DepthEnable=TRUE; p.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ZERO;
    p.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_LESS_EQUAL;
    ComPtr<ID3D12PipelineState> candidate;
    if (FAILED(device_->get()->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&candidate)))) {
        status_=u8"VFXの描画設定を作れません。直前の描画を維持します。"; diagnostics=status_; return false;
    }
    // GPU待ちは呼出し元で済ませる。成功した候補だけを公開する。
    pipeline_.Swap(candidate);
    status_=u8"VFXシェーダー反映済み（画像不使用）";
    return true;
}
void combat_vfx_renderer12::render(ID3D12GraphicsCommandList* commands,const transform_component& tr,
    const combat_vfx_emitter_component& source,const XMFLOAT4X4& view,const XMFLOAT4X4& projection)
{
    if (!commands || !mapped_ || !pipeline_ || !source.enabled) return;
    auto e=source; combat_vfx_system::sanitize(e);
    if (e.age>=e.lifetime || e.intensity<=0) return;
    if (draws_>=max_draws_per_frame) { ++dropped_; return; }
    constants c{};
    XMStoreFloat4x4(&c.view_projection,XMLoadFloat4x4(&view)*XMLoadFloat4x4(&projection));
    XMMATRIX orientation;
    if (e.billboard) {
        orientation=XMMatrixInverse(nullptr,XMLoadFloat4x4(&view));
        // 逆Viewの移動成分は使わず、カメラの右・上だけを借りる。
    } else orientation=XMMatrixRotationRollPitchYaw(XMConvertToRadians(tr.rotation[0]),XMConvertToRadians(tr.rotation[1]),XMConvertToRadians(tr.rotation[2]));
    const float angle=XMConvertToRadians(e.rotation_degrees+(e.billboard?tr.rotation[2]:0));
    XMVECTOR right=XMVector3TransformNormal(XMVectorSet(std::cos(angle),std::sin(angle),0,0),orientation);
    XMVECTOR up=XMVector3TransformNormal(XMVectorSet(-std::sin(angle),std::cos(angle),0,0),orientation);
    right*=e.size[0]*tr.scale3[0]; up*=e.size[1]*tr.scale3[1];
    c.center_progress={tr.position[0],tr.position[1],tr.position[2],e.age/e.lifetime};
    XMStoreFloat4(&c.right_kind,right); c.right_kind.w=float(e.kind);
    XMStoreFloat4(&c.up_seed,up); c.up_seed.w=float(e.seed);
    c.tint_intensity={e.tint[0],e.tint[1],e.tint[2],e.intensity};
    const size_t offset=(size_t(frame_index_)*max_draws_per_frame+draws_++)*256;
    std::memcpy(mapped_+offset,&c,sizeof(c));
    commands->SetGraphicsRootSignature(root_.Get()); commands->SetPipelineState(pipeline_.Get());
    commands->SetGraphicsRootConstantBufferView(0,upload_->GetGPUVirtualAddress()+offset);
    commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commands->DrawInstanced(6,1,0,0);
}
