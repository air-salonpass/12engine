// 動的パラメーターを持つPixel ShaderとしてSM5/SM6両方の構文を確認する。
#include "../../Rendering/Effects/ProceduralCombatVfx.hlsli"
cbuffer Test : register(b0) {float4 parameters;float3 tint;};
float4 main(float4 p:SV_POSITION,float2 uv:TEXCOORD0):SV_TARGET {
 return EvaluateCombatVfx(uv,parameters.x,parameters.y,parameters.z,tint);
}
