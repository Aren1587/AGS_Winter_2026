#include "../Common/Pixel/PixelShader2DHeader.hlsli"

// 衝撃波(空間が歪むリング)のポストエフェクト
// 画面のコピーを tex(t0) で受け取り、リングの部分だけ外側へ押し出すように歪める

// 定数バッファ：スロット4番目(b4と書く)
cbuffer cbParam : register(b4)
{
	float2 g_center;     // 中心(UV)
	float  g_radius;     // リングの半径(画面の高さ = 1)
	float  g_thickness;  // リングの太さ(画面の高さ = 1)

	float  g_strength;   // 歪みの強さ(UV)
	float  g_aspect;     // 画面の横 / 縦
	float  g_rim;        // 縁の光の強さ
	float  g_chroma;     // 色ずれの強さ(0~1)
}

float4 main(PS_INPUT PSInput) : SV_TARGET
{
	// UV は画面の位置から作る
	// (PS_INPUT の uv は DxLib の頂点シェーダーの出力と並びがずれていて、
	//  常に (1,1) が入ってしまうため。SkyPS・BladeTint と同じやり方)
	float texW, texH;
	tex.GetDimensions(texW, texH);
	float2 uv = PSInput.svPos.xy / float2(texW, texH);

	// 縦横比をそろえた空間で、中心からの距離と向きを求める
	float2 d = uv - g_center;
	d.x *= g_aspect;
	float dist = length(d);
	float2 dir = (dist > 0.0001f) ? d / dist : float2(0.0f, 0.0f);

	// リングの帯(中心で1、帯の外で0)
	float x = (dist - g_radius) / g_thickness;
	float band = saturate(1.0f - abs(x));
	band = band * band * (3.0f - 2.0f * band);

	// 帯の内側寄りほど強く押し出す(レンズの縁のような見た目)
	float push = band * (x < 0.0f ? 1.0f : 0.6f);

	// 中心寄りを読む = 絵が外へ押し出されて見える
	float2 offs = -dir * g_strength * push;
	offs.x /= g_aspect;

	// RGB を少しずつずらして読む(色ずれ)
	float2 ca = offs * g_chroma * 0.35f;
	float r = tex.Sample(texSampler, uv + offs + ca).r;
	float g = tex.Sample(texSampler, uv + offs).g;
	float b = tex.Sample(texSampler, uv + offs - ca).b;
	float3 col = float3(r, g, b);

	// 縁をうっすら光らせる(青白)
	float rim = pow(band, 4.0f) * g_rim;
	col += rim * float3(0.75f, 0.88f, 1.0f);

	return float4(col, 1.0f);
}
