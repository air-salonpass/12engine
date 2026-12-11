// モデル用。保存で反映。register・入出力形式は維持して色や照明を調整してください。

Texture2D<float> sun_shadow_map : register(t12);
SamplerState shadow_point_clamp : register(s2);
cbuffer LightingConstants : register(b2) {
 row_major float4x4 light_view_projection;
 float4 sun_color_intensity;
 float4 sky_color_intensity;
 float4 ground_color_intensity;
 float4 shadow_parameters;
 float4 sun_direction;
 float4 weather;
};

// 空側を青、地面側を暖色にし、向きに応じた間接光を作る。実写HDRIは不要。
float3 procedural_environment(float3 direction) {
 float sky = pow(saturate(direction.y * 0.5 + 0.5), 0.7);
 return lerp(ground_color_intensity.rgb, sky_color_intensity.rgb, sky) * sky_color_intensity.a;
}

// 画面外の遮蔽物も光源視点の深度に記録される。画面空間の影と異なり、カメラ外で消えない。
float sunlight_visibility(float3 world_position, float3 world_normal) {
 if (shadow_parameters.x <= 0) return 1;
 float4 clip = mul(float4(world_position + world_normal * shadow_parameters.w, 1), light_view_projection);
 float3 projected = clip.xyz / max(clip.w, 0.0001);
 float2 uv = projected.xy * float2(0.5, -0.5) + 0.5;
 if (any(uv <= 0) || any(uv >= 1) || projected.z <= 0 || projected.z >= 1) return 1;
 float visibility = 0;
 // 3x3の深度比較を平均し、影の輪郭を和らげる。自己影の縞はbiasと法線押出しで抑える。
 [unroll] for (int y=-1; y<=1; ++y) {
  [unroll] for (int x=-1; x<=1; ++x) {
   float sample_depth = sun_shadow_map.SampleLevel(shadow_point_clamp, uv + float2(x,y)*shadow_parameters.z, 0);
   visibility += (projected.z - shadow_parameters.y <= sample_depth) ? 1.0 : 0.0;
  }
 }
 return lerp(1.0, visibility / 9.0, saturate(shadow_parameters.x));
}

cbuffer SceneConstants : register(b0) {
 row_major float4x4 world; row_major float4x4 view; row_major float4x4 projection;
 row_major float4x4 inverse_view;
 row_major float4x4 normal_world;
 float4 base_color_factor; float4 emissive_metallic; float4 roughness_flags;
 uint skinned; float3 scene_padding;
 float4 environment_parameters;
 float4 light_direction;
};
cbuffer JointConstants : register(b1) { row_major float4x4 joint_matrices[256]; };
Texture2D base_color_texture:register(t0); Texture2D metallic_roughness_texture:register(t1);
Texture2D normal_texture:register(t2); Texture2D occlusion_texture:register(t3); Texture2D emissive_texture:register(t4);
TextureCube diffuse_iem:register(t5); TextureCube specular_pmrem:register(t6); Texture2D brdf_lut:register(t7);
SamplerState material_sampler:register(s0);
SamplerState environment_sampler:register(s1);
struct VSInput { float3 position:POSITION; float3 normal:NORMAL; float4 tangent:TANGENT;
 float2 texcoord:TEXCOORD; uint4 joints:JOINTS; float4 weights:WEIGHTS; float3 color:COLOR0; };
struct VSOutput { float4 position:SV_POSITION; float3 normal:NORMAL; float3 tangent:TANGENT;
 float tangent_sign:TANGENT1; float2 uv:TEXCOORD; float3 view_position:TEXCOORD1; float3 world_position:TEXCOORD2; float3 color:COLOR0; };
struct PSOutput { float4 color:SV_TARGET0; float4 normal:SV_TARGET1; };
VSOutput VSMain(VSInput input) {
 float4 p=float4(input.position,1); float3 n=input.normal; float3 t=input.tangent.xyz;
 if(skinned!=0) { float4x4 s=joint_matrices[input.joints.x]*input.weights.x;
  s+=joint_matrices[input.joints.y]*input.weights.y; s+=joint_matrices[input.joints.z]*input.weights.z;
  s+=joint_matrices[input.joints.w]*input.weights.w; p=mul(p,s); n=mul(n,(float3x3)s); t=mul(t,(float3x3)s); }
 float4 wp=mul(p,world); float4 vp=mul(wp,view); VSOutput o; o.position=mul(vp,projection);
 // 法線は逆転置行列で変換する。壁などの非一様Scaleで照明が歪むことを防ぐ。
 o.normal=normalize(mul(mul(n,(float3x3)normal_world),(float3x3)view));
 o.tangent=mul(mul(t,(float3x3)world),(float3x3)view);
 o.tangent_sign=input.tangent.w*(determinant((float3x3)world)<0?-1:1); o.uv=input.texcoord; o.color=input.color;
 o.view_position=vp.xyz; o.world_position=wp.xyz; return o;
}
// 影用には色を出力せず、MASK材質の穴だけを通常表示と同じAlpha Cutoffで判定する。
void PSShadow(VSOutput input) {
 if((uint)roughness_flags.z==1) {
  float alpha=base_color_factor.a;
  if(((uint)roughness_flags.y&1)!=0) alpha*=base_color_texture.Sample(material_sampler,input.uv).a;
  clip(alpha-roughness_flags.w);
 }
}
float stone_hash(float3 p) { return frac(sin(dot(p,float3(127.1,311.7,74.7)))*43758.5453); }
float stone_noise(float3 p) {
 float3 cell=floor(p); float3 f=frac(p); f=f*f*(3-2*f);
 float a=lerp(stone_hash(cell),stone_hash(cell+float3(1,0,0)),f.x);
 float b=lerp(stone_hash(cell+float3(0,1,0)),stone_hash(cell+float3(1,1,0)),f.x);
 float c=lerp(stone_hash(cell+float3(0,0,1)),stone_hash(cell+float3(1,0,1)),f.x);
 float d=lerp(stone_hash(cell+float3(0,1,1)),stone_hash(cell+float3(1,1,1)),f.x);
 return lerp(lerp(a,b,f.y),lerp(c,d,f.y),f.z);
}
PSOutput PSMain(VSOutput input, bool front_face:SV_IsFrontFace) {
 uint flags=(uint)roughness_flags.y; float4 base=base_color_factor; base.rgb*=input.color;
 if((flags&1)!=0) { float4 tex=base_color_texture.Sample(material_sampler,input.uv); base*=float4(pow(tex.rgb,2.2),tex.a); }
 if((uint)roughness_flags.z==1 && base.a<roughness_flags.w) discard;
 float metallic=emissive_metallic.w; float roughness=roughness_flags.x;
 if((flags&2)!=0) { float4 mr=metallic_roughness_texture.Sample(material_sampler,input.uv); metallic*=mr.b; roughness*=mr.g; }
 // 石材だけに微細な色と粗さの差を加える。一般のアート材質は変更しない。
 if((flags&64)!=0) {
  float grain=stone_noise(input.world_position*7.0);
  float coarse=stone_noise(input.world_position*1.7);
  float detail_fade=saturate(1-length(fwidth(input.world_position))*10);
  base.rgb*=lerp(0.88,1.10,coarse)*lerp(1,lerp(0.9,1.08,grain),detail_fade);
  roughness=saturate(roughness+(grain-0.5)*0.12);
 }
 // TERRAIN_GRASS 広い色むらと細かい粒を分け 遠景では細部を弱める
 if ((flags & 384u) != 0) {
  float3 p=input.world_position;
  float patch=stone_noise(p*0.11);
  float grain=stone_noise(p*5.0);
  float fade=saturate(1-length(fwidth(p))*5);
  float slope=1-abs(normalize(mul(input.normal,(float3x3)inverse_view)).y);
  if ((flags & 128u) != 0) {
   base.rgb *= lerp(float3(.65,.71,.53),float3(1.27,1.25,.85),patch);
   base.rgb = lerp(base.rgb,base.rgb*float3(.83,.69,.58)*lerp(.75,1.16,patch),saturate((slope-.08)*4));
  } else base.rgb *= lerp(float3(.65,.78,.57),float3(1.36,1.21,.86),patch);
  base.rgb *= lerp(1,lerp(.80,1.18,grain),fade);
 }
 // TERRAIN_WETNESS 地形の窪みと平らな場所の濡れを強める
 // 濡れた土は暗くなり 粗さを下げて太陽と空の反射を出す
 float puddle=0;
 if ((flags & 512u) != 0 && weather.w > .001) {
  float3 up=normalize(mul(input.normal,(float3x3)inverse_view));
  float patch=stone_noise(input.world_position*float3(.36,.12,.36));
  float sheen=smoothstep(.36,.85,weather.w*(.67+.61*patch))*smoothstep(.78,.98,up.y);
  base.rgb*=1-weather.w*(.24+.22*patch);
  roughness=lerp(roughness,.22,weather.w*.55);
  float fill=weather.w*ground_color_intensity.w;
  float border=.29-fill*.23;
  puddle=smoothstep(border,border+.025,input.uv.x+(patch-.5)*.025)*smoothstep(.34,.68,fill);
  roughness=lerp(roughness,.095,sheen*.88);
  roughness=lerp(roughness,.055,puddle);
  base.rgb*=1-puddle*.34;
 }
 roughness=clamp(roughness,0.045,1); metallic=saturate(metallic);
 float3 n=normalize(input.normal);
 if((flags&4)!=0) { float3 t=normalize(input.tangent-n*dot(n,input.tangent)); float3 b=cross(n,t)*input.tangent_sign;
  float3 map=normal_texture.Sample(material_sampler,input.uv).xyz*2-1; n=normalize(map.x*t+map.y*b+map.z*n); }
 if(!front_face && scene_padding.y>0.5 && (flags&256u)==0) n=-n;
 // TERRAIN_PUDDLES 水面の向きに寄せて空を反射する 雨の間は水面に小さな波紋を出す
 if(puddle>.001) {
  float2 tile=input.world_position.xz*1.6;
  float seed=stone_hash(float3(floor(tile),0));
  float2 offset=frac(tile)-.5;
  float radius=length(offset);
  float phase=frac(weather.z*(.95+seed*.65)+seed);
  float wave=sin((radius-phase*.60)*87)*saturate(1-abs(radius-phase*.60)*10);
  float ripple=wave*(1-phase)*weather.y*.055*saturate(1-length(fwidth(tile)));
  float3 water_n=normalize(float3(offset.x*ripple,1,offset.y*ripple));
  n=normalize(lerp(n,mul(water_n,(float3x3)view),puddle));
 }
 float ao=(flags&8)!=0?occlusion_texture.Sample(material_sampler,input.uv).r:1;
 float3 emissive=emissive_metallic.rgb;
 if((flags&16)!=0) emissive*=pow(emissive_texture.Sample(material_sampler,input.uv).rgb,2.2);
 float3 v=normalize(-input.view_position); float light_length=length(light_direction.xyz);
 float3 l=light_direction.xyz/max(light_length,0.0001); float3 h=normalize(v+l);
 float nv=saturate(dot(n,v)); float nl=saturate(dot(n,l)); float nh=saturate(dot(n,h)); float vh=saturate(dot(v,h));
 float alpha=max(roughness*roughness,0.04); float a2=alpha*alpha; float denominator=nh*nh*(a2-1)+1;
 float d=a2/max(3.14159265*denominator*denominator,0.0001);
 float k=(roughness+1)*(roughness+1)/8; float geometry=(nv/(nv*(1-k)+k))*(nl/(nl*(1-k)+k));
 float3 f0=lerp(float3(0.04,0.04,0.04),base.rgb,metallic); float3 fresnel=f0+(1-f0)*pow(1-vh,5);
 float3 specular=d*geometry*fresnel/max(4*nv*nl,0.001); float3 diffuse=(1-fresnel)*(1-metallic)*base.rgb/3.14159265;
 // 空と地面からの間接光を、面の向きと粗さに応じて近似する。外部HDRIが無くても金属が黒くならない。
 // 厚い雨雲の下では水面へ映る直射光も弱める
 if ((flags&512u)!=0) specular*=lerp(1,.18,weather.y*weather.w);
 float3 n_world=normalize(mul(n,(float3x3)inverse_view));
 float3 reflection_world=normalize(mul(reflect(-v,n),(float3x3)inverse_view));
 float3 rough_fresnel=f0+(max(float3(1-roughness,1-roughness,1-roughness),f0)-f0)*pow(1-nv,5);
 float3 kd=(1-rough_fresnel)*(1-metallic);
 float3 ambient=(kd*base.rgb*procedural_environment(n_world)+
  procedural_environment(reflection_world)*rough_fresnel*lerp(0.9,0.35,roughness))*ao;
 if(environment_parameters.z>0.5) {
  float3 irradiance=diffuse_iem.SampleLevel(environment_sampler,n_world,0).rgb;
  float mip_level=roughness*max(environment_parameters.y-1,0);
  float3 prefiltered=specular_pmrem.SampleLevel(environment_sampler,reflection_world,mip_level).rgb;
  float2 brdf=brdf_lut.SampleLevel(environment_sampler,float2(nv,roughness),0).rg;
  float3 ibl=(kd*base.rgb*irradiance+prefiltered*(rough_fresnel*brdf.x+brdf.y))*ao*environment_parameters.x;
  ambient+=ibl;
 }
 float pool_fresnel=.075+.62*pow(1-nv,4);
 ambient=lerp(ambient,ambient*.46+procedural_environment(reflection_world)*pool_fresnel,puddle);
 float shadow=scene_padding.x>0.5?1:sunlight_visibility(input.world_position,n_world);
 float3 color=(diffuse+specular)*nl*sun_color_intensity.rgb*sun_color_intensity.a*shadow+
  ambient+emissive;
 PSOutput o; o.color=float4(color,base.a); o.normal=float4(n*0.5+0.5,1); return o;
}