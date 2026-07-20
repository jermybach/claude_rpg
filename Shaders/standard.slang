// standard.slang — HL2-style blinn-phong + exp2 fog (docs/03 §4).
// Cooked to DXBC by ShaderCook (slangc, -matrix-layout-row-major); cbuffer
// layouts mirrored in Source/Engine/Render/ShaderInterop.h — keep in sync.

cbuffer FrameCB : register(b0)
{
    float4x4 g_viewProj;
    float4   g_camPos;            // xyz = position
    float4   g_fogColorDensity;   // rgb = color, w = density
    float4   g_lightDir;          // xyz = direction (world, towards surface)
    float4   g_lightColor;        // rgb
    float4   g_ambient;           // rgb
};

cbuffer ObjectCB : register(b1)
{
    float4x4 g_world;
};

Texture2D    g_albedo  : register(t0);
SamplerState g_sampler : register(s0);

struct VSIn {
    float3 pos    : POSITION;
    float3 normal : NORMAL;
    float2 uv     : TEXCOORD0;
};

struct VSOut {
    float4 pos    : SV_Position;
    float3 wpos   : TEXCOORD1;
    float3 normal : NORMAL;
    float2 uv     : TEXCOORD0;
};

[shader("vertex")]
VSOut vsMain(VSIn i)
{
    VSOut o;
    float4 wpos = mul(float4(i.pos, 1), g_world);
    o.wpos = wpos.xyz;
    o.pos = mul(wpos, g_viewProj);
    o.normal = mul(float4(i.normal, 0), g_world).xyz;   // uniform scale only (docs: Transform)
    o.uv = i.uv;
    return o;
}

[shader("fragment")]
float4 psMain(VSOut i) : SV_Target
{
    float3 albedo = g_albedo.Sample(g_sampler, i.uv).rgb;
    float3 vN = normalize(i.normal);
    float3 vL = -normalize(g_lightDir.xyz);
    float ndl = saturate(dot(vN, vL));

    // half-lambert-ish wrap keeps shadow side readable (HL2 look, not PBR)
    float wrap = ndl * 0.8 + 0.2;

    float3 vV = normalize(g_camPos.xyz - i.wpos);
    float3 vH = normalize(vL + vV);
    float spec = pow(saturate(dot(vN, vH)), 32.0) * 0.35 * ndl;

    float3 color = albedo * (g_ambient.rgb + wrap * g_lightColor.rgb) + spec * g_lightColor.rgb;

    float dist = length(g_camPos.xyz - i.wpos);
    float fogT = 1.0 - exp(-pow(dist * g_fogColorDensity.w, 2.0));
    color = lerp(color, g_fogColorDensity.rgb, saturate(fogT));

    return float4(color, 1);
}
