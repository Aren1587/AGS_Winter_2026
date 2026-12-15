// 斬撃ラインの光(敵モデルへの重ね描き用)
// 切断面に近いピクセルだけを光らせ、それ以外は捨てる。加算合成で使う

// VS/PS共通
#include "../Common/VertexToPixelHeader.hlsli"

// IN
#define PS_INPUT VertexToPixelLit

// PS
#include "../Common/Pixel/PixelShader3DHeader.hlsli"

cbuffer cbParam : register(b4)
{
    float4 g_plane;      // xyz:切断面の法線  w:-dot(法線, 切断面上の点)
    float4 g_center;     // xyz:光の中心(敵の上)  w:線の半分の長さ
    float4 g_lineDir;    // xyz:線の向き(切断面の中で画面に沿う向き)
    float4 g_coreColor;  // rgb:芯の色  w:芯の幅
    float4 g_glowColor;  // rgb:外側の色  w:光のにじむ幅
    float4 g_param;      // x:全体の強さ
}

float4 main(PS_INPUT PSInput) : SV_TARGET0
{
    float3 pos = PSInput.worldpos;

    // 切断面からの距離
    float dist = abs(dot(pos, g_plane.xyz) + g_plane.w);

    // 線の中央ほど明るく、端へ行くほど細く暗く
    float along = abs(dot(pos - g_center.xyz, g_lineDir.xyz)) / g_center.w;
    float taper = saturate(1.0f - along * along);

    // 芯(細く白っぽい)と、外側のにじみ(青)
    float coreWidth = g_coreColor.w * taper;
    float glowWidth = g_glowColor.w * taper;
    float core = 1.0f - smoothstep(0.0f, max(coreWidth, 0.0001f), dist);
    float glow = saturate(1.0f - dist / max(glowWidth, 0.0001f));
    glow *= glow;

    float3 rgb = (g_coreColor.rgb * core + g_glowColor.rgb * glow) * taper * g_param.x;

    // 光らない所は描かない
    if (max(rgb.r, max(rgb.g, rgb.b)) < 0.004f)
    {
        discard;
    }

    return float4(rgb, 1.0f);
}
