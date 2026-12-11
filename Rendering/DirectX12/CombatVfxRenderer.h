#pragma once
#include "Renderer.h"
#include "../Components/CombatVfxEmitterComponent.h"
#include "../Components/TransformComponent.h"
#include <DirectXMath.h>
#include <string>

// 画像不要のVFXをHDR色へ加算する。深度は読むだけで、法線・影には書かない。
// 呼出し元は1色RTVとシーンDSVをbindし、begin_frameは同じGPUフレームで一度だけ呼ぶ。
class combat_vfx_renderer12
{
public:
    static constexpr UINT max_draws_per_frame=1024;
    bool initialize(std::shared_ptr<directx12_device> device);
    void begin_frame(UINT index) { frame_index_=index%directx12_renderer::frame_count; draws_=0; dropped_=0; }
    bool reload_shader(const std::string& source, std::string& diagnostics);
    static std::string read_shader();
    const std::string& status() const { return status_; }
    bool available() const { return pipeline_!=nullptr; }
    UINT dropped() const { return dropped_; }
    void render(ID3D12GraphicsCommandList* commands, const transform_component& transform,
        const combat_vfx_emitter_component& emitter, const DirectX::XMFLOAT4X4& view,
        const DirectX::XMFLOAT4X4& projection);
private:
    struct constants {
        DirectX::XMFLOAT4X4 view_projection;
        DirectX::XMFLOAT4 center_progress;
        DirectX::XMFLOAT4 right_kind;
        DirectX::XMFLOAT4 up_seed;
        DirectX::XMFLOAT4 tint_intensity;
    };
    std::shared_ptr<directx12_device> device_;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> root_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipeline_;
    Microsoft::WRL::ComPtr<ID3D12Resource> upload_;
    std::byte* mapped_=nullptr;
    UINT frame_index_=0, draws_=0, dropped_=0;
    std::string status_;
};
