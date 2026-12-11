// 外部画像・リソース宣言を持たない戦闘VFX。SM5/SM6のPixel Shaderから使う。
// UVは0..1、progressは保存済みage/lifetime、seedは固定ID由来の値を渡す。
// 戻り値RGBは非プリマルチのHDR色。加算合成はSrcAlpha / Oneを使用する。
#ifndef PROCEDURAL_COMBAT_VFX_INCLUDED
#define PROCEDURAL_COMBAT_VFX_INCLUDED

float CombatVfxHash(float2 p)
{
    p = frac(p * float2(0.1031, 0.11369));
    p += dot(p, p.yx + 19.19);
    return frac((p.x + p.y) * p.x);
}
float CombatVfxNoise(float2 p)
{
    float2 c = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(CombatVfxHash(c), CombatVfxHash(c + float2(1,0)), f.x),
                lerp(CombatVfxHash(c + float2(0,1)), CombatVfxHash(c + 1), f.x), f.y);
}
float CombatVfxFbm(float2 p)
{
    return 0.57 * CombatVfxNoise(p) + 0.28 * CombatVfxNoise(p * 2.07 + 7.1)
         + 0.15 * CombatVfxNoise(p * 4.13 + 23.7);
}
// 距離場の輪郭だけを光らせる。中心まで白く塗り潰さない。
float CombatVfxStroke(float distanceToLine, float width)
{
    float aa = max(fwidth(distanceToLine), 0.003);
    return 1.0 - smoothstep(width, width + aa, abs(distanceToLine));
}
float CombatVfxSegment(float2 p, float2 a, float2 b)
{
    float2 d = b - a;
    return length(p - a - d * saturate(dot(p-a,d) / max(dot(d,d), 0.0001)));
}
float2 CombatVfxRotate(float2 p, float a)
{
    float s = sin(a), c = cos(a);
    return float2(c*p.x-s*p.y, s*p.x+c*p.y);
}

float4 EvaluateCombatVfx(float2 uv, float progress, float kind, float seed, float3 tint)
{
    // 終端では完全に消す。範囲外UVも黒透明にし、板の外縁を出さない。
    if (progress < 0 || progress >= 1 || any(uv < 0) || any(uv > 1)) return 0;
    float t = saturate(progress);
    int k = (int)floor(kind + 0.5);
    float2 p = uv * 2 - 1;
    float r = length(p);
    float outer = 1 - smoothstep(0.82, 0.99, r);
    float fade = (1 - smoothstep(0.40, 1.0, t));
    float n = CombatVfxFbm(p * 7 + float2(seed * 0.173, -t * 4));
    float erosion = smoothstep(t * 0.70 - 0.18, t * 0.70 + 0.13, n);
    float white = 0, body = 0, halo = 0;

    if (k == 1 || k == 13 || k == 14 || k == 16)
    {
        // 上昇炎・紫電・接近残光：流れる細いリボン。向きは呼出し側で板を回す。
        float2 q = p;
        if (k == 16) q = float2(p.y, -p.x);
        float flow = CombatVfxFbm(float2(q.y*7 - t*6, seed + q.x*2));
        float bend = sin(q.y*8 + t*9 + seed) * 0.12 + (flow-0.5)*0.24;
        float width = lerp(0.14,0.025,saturate((q.y+1)*0.5));
        float ribbon = CombatVfxStroke(q.x-bend, width) * (1-smoothstep(0.55,0.95,abs(q.y)));
        body = ribbon * erosion;
        white = CombatVfxStroke(q.x-bend, 0.012) * ribbon * 0.62;
        halo = ribbon * 0.09;
        if (k == 14)
        {
            float y = q.y*6 + t*3;
            float cell = floor(y);
            float jag = lerp(CombatVfxHash(float2(cell,seed)),CombatVfxHash(float2(cell+1,seed)),frac(y));
            float bolt = CombatVfxStroke(q.x-(jag-0.5)*0.48,0.012);
            body = bolt * (1-smoothstep(0.6,0.96,abs(q.y)));
            white = body * 0.75;
        }
    }
    else if (k == 3 || k == 8 || k == 15)
    {
        // 溜め：収束する破線の輪と小さな核。掌の輪郭を残すため中心は小さくする。
        float ringR = lerp(0.75,0.18,t);
        float angle = atan2(p.y,p.x);
        float arcs = smoothstep(-0.3,0.25,sin(angle*3 + t*8 + seed));
        body = CombatVfxStroke(r-ringR+(n-0.5)*0.045,0.018) * arcs;
        white = (1-smoothstep(0.025,0.105,r)) * 0.65;
        halo = exp(-r*r*32) * 0.12;
        body += CombatVfxStroke(r-ringR*0.67,0.009) * (1-arcs)*0.5;
    }
    else if (k == 4 || k == 9 || k == 10 || k == 11 || k == 12)
    {
        // 風圧・ガード・パリィ：中心を空けた弧。ラッシュだけ斜めの残光を重ねる。
        float2 q = CombatVfxRotate(p, t*2 + seed);
        float rr = length(q * float2(1, k == 4 ? 1.8 : 1));
        float a = atan2(q.y,q.x);
        float radius = lerp(0.22,0.82,sqrt(t));
        float gaps = smoothstep(-0.5,0.0,sin(a*2 + n*1.4));
        body = CombatVfxStroke(rr-radius,0.025) * gaps * erosion;
        white = CombatVfxStroke(rr-radius,0.006) * gaps * 0.5;
        body += CombatVfxStroke(rr-radius*0.75,0.012) * (1-gaps) * 0.5;
        if (k == 10) {
            float2 q2 = CombatVfxRotate(p,-0.45);
            body += CombatVfxStroke(q2.y+sin(q2.x*7+t*5)*0.06,0.025)*(1-smoothstep(0.1,0.95,abs(q2.x)))*erosion;
        }
    }
    else if (k == 18)
    {
        // 波動：右へ進む小さな核と左へなびく尾。左右反転は呼出し側UVで行う。
        float2 q = p-float2(0.32,0);
        float core = 1-smoothstep(0.035,0.16,length(q));
        float tail = saturate((0.45-p.x)*0.8) * smoothstep(-1,-0.6,p.x);
        float ribbonY = sin(p.x*9-t*13+seed)*0.08 + (n-0.5)*0.10;
        body = CombatVfxStroke(p.y-ribbonY,0.035+tail*0.09)*tail*erosion;
        body += CombatVfxStroke(length(q)-0.22,0.023)*erosion;
        white = core * 0.9;
        halo = exp(-dot(q,q)*24)*0.13;
    }
    else
    {
        // 打撃・必殺・相殺・とどめ：白芯、膨張輪、固定seedによる方向性ある火花。
        // k=0/2も着弾として使用できる。毎描画の乱数や絶対時刻は使わない。
        float power = (k == 6 || k == 7 || k == 17) ? 1.2 : 1;
        float radius = lerp(0.09,0.86,sqrt(t));
        body = CombatVfxStroke(r-radius+(n-0.5)*0.045,0.014)*erosion*0.75;
        white = exp(-r*r*340) * (1-smoothstep(0.04,0.32,t));
        [unroll] for (int i=0;i<9;++i)
        {
            float h = CombatVfxHash(float2((float)i+3,seed+9));
            float angle = (float)i * 2.39996 + (h-0.5)*0.46 + seed*0.031;
            float2 d = float2(cos(angle),sin(angle));
            float tip = (0.15 + 0.70*t) * lerp(0.6,1,h);
            float2 a = d * max(0.03,tip-0.25*(1-t));
            float spark = CombatVfxStroke(CombatVfxSegment(p,a,d*tip), lerp(0.012,0.004,t));
            body += spark * power;
            white += spark * (1-t) * 0.38;
        }
        if (k == 17) {
            float2 q = CombatVfxRotate(p,seed*0.11);
            body += CombatVfxStroke(q.y+0.14*sin(q.x*4),0.016)*erosion;
        }
        halo = exp(-r*r*40)*(1-t)*0.10;
    }
    float coverage = saturate((body+white+halo)*outer*fade);
    // RGBはcoverageで乗算しない。呼出し側のSrcAlphaで一度だけ濃さを掛ける。
    float heat = saturate(white / max(body+white,0.001));
    float3 rgb = lerp(max(tint,0),float3(1.7,1.65,1.5),heat*0.78);
    return float4(rgb*(1+heat*0.7),coverage);
}
#endif
