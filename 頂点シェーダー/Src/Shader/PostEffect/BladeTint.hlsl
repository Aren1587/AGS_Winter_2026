#include "../Common/Pixel/PixelShader2DHeader.hlsli"

// 斬撃モード中の画面の色(ポストエフェクト)
// 画面のコピーを tex(t0) で受け取り、
//  ・色を抜いて、明るさに応じた青の濃淡に置き換える
//  ・画面の端ほど濃い青に沈める(ビネット)
// 火花や斬撃の光はこのあとに描くので、元の色のまま浮き上がる

// 定数バッファ：スロット4番目(b4と書く)
cbuffer cbParam : register(b4)
{
	float  g_rate;       // 効き具合(0:通常の画面 ～ 1:斬撃モードの画面)
	float  g_aspect;     // 画面の横 / 縦
	float  g_vignette;   // 端を暗くする強さ(0～1)
	float  g_keepColor;  // 元の色をどれだけ残すか(0～1)

	float4 g_darkColor;  // 暗い所の色
	float4 g_lightColor; // 明るい所の色
}

float4 main(PS_INPUT PSInput) : SV_TARGET
{
	// UV は画面の位置から作る
	// (PS_INPUT の uv は DxLib の頂点シェーダーの出力と並びがずれていて、
	//  常に (1,1) が入ってしまうため。SkyPS と同じやり方)
	float texW, texH;
	tex.GetDimensions(texW, texH);
	float2 uv = PSInput.svPos.xy / float2(texW, texH);

	float3 src = tex.Sample(texSampler, uv).rgb;

	// 明るさ(人の目の感じ方に合わせた重み)
	float lum = dot(src, float3(0.2126f, 0.7152f, 0.0722f));

	// 明るさで暗い青 → 明るい水色 に置き換える
	float3 blade = lerp(g_darkColor.rgb, g_lightColor.rgb, saturate(lum));

	// 元の色を少しだけ残す(真っ青の一色にならないように)
	blade = lerp(blade, src * g_lightColor.rgb, g_keepColor);

	// 画面の端ほど暗い青に沈める
	float2 d = uv - 0.5f;
	d.x *= g_aspect;
	float edge = smoothstep(0.35f, 0.95f, length(d));
	blade = lerp(blade, g_darkColor.rgb, edge * g_vignette);

	float3 col = lerp(src, blade, g_rate);
	return float4(col, 1.0f);
}
