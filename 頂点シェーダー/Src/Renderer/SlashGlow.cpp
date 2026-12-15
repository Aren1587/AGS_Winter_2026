#include <vector>
#include <utility>
#include "../Application.h"
#include "SlashGlow.h"

namespace
{
	// ピクセル定数バッファの並び(SlashGlowPS.hlsl の cbParam と合わせる)
	enum PS_BUF
	{
		PS_PLANE,
		PS_CENTER,
		PS_LINE_DIR,
		PS_CORE_COLOR,
		PS_GLOW_COLOR,
		PS_PARAM,
		PS_BUF_NUM
	};

	// ピクセルシェーダー用オリジナル定数バッファのスロット(VertexRenderer と同じ)
	constexpr int CONSTANT_BUF_SLOT_PS = 4;

	// 見た目(要調整)
	constexpr FLOAT4 CORE_COLOR = { 0.88f, 1.0f, 1.0f, 1.5f };   // rgb:芯の色  w:芯の幅
	constexpr FLOAT4 GLOW_COLOR = { 0.1f, 0.6f, 1.0f, 8.0f };    // rgb:外側の色  w:にじむ幅
	constexpr float  INTENSITY = 1.5f;                            // 全体の強さ

	int LoadVS(const char* name)
	{
		return LoadVertexShader((Application::PATH_SHADER + name).c_str());
	}
}

SlashGlow::SlashGlow(void)
{
	shaderVS1Frame_ = LoadVS("SlashGlow1FrameVS.cso");
	shaderVS4Frame_ = LoadVS("SlashGlowVS.cso");
	shaderVS8Frame_ = LoadVS("SlashGlow8FrameVS.cso");

	shaderPS_ = LoadPixelShader((Application::PATH_SHADER + "SlashGlowPS.cso").c_str());
	constBufPS_ = CreateShaderConstantBuffer(sizeof(FLOAT4) * PS_BUF_NUM);
}

SlashGlow::~SlashGlow(void)
{
	for (int h : { shaderVS1Frame_, shaderVS4Frame_, shaderVS8Frame_ })
	{
		if (h != -1) DeleteShader(h);
	}
	if (shaderPS_ != -1) DeleteShader(shaderPS_);
	if (constBufPS_ != -1) DeleteShaderConstantBuffer(constBufPS_);
}

int SlashGlow::GetShaderVS(int vertexType) const
{
	switch (vertexType)
	{
	case DX_MV1_VERTEX_TYPE_1FRAME: return shaderVS1Frame_;
	case DX_MV1_VERTEX_TYPE_4FRAME: return shaderVS4Frame_;
	case DX_MV1_VERTEX_TYPE_8FRAME: return shaderVS8Frame_;
	default:                        return -1;   // 法線マップ付きなどは未対応
	}
}

void SlashGlow::Draw(int modelId, const VECTOR& origin, const VECTOR& normal,
	const VECTOR& center, const VECTOR& lineDir, float halfLength)
{
	if (shaderPS_ == -1 || constBufPS_ == -1) return;

	// ピクセル定数バッファを書き込む
	FLOAT4* buf = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(constBufPS_));
	buf[PS_PLANE] = { normal.x, normal.y, normal.z, -VDot(normal, origin) };
	buf[PS_CENTER] = { center.x, center.y, center.z, halfLength };
	buf[PS_LINE_DIR] = { lineDir.x, lineDir.y, lineDir.z, 0.0f };
	buf[PS_CORE_COLOR] = CORE_COLOR;
	buf[PS_GLOW_COLOR] = GLOW_COLOR;
	buf[PS_PARAM] = { INTENSITY, 0.0f, 0.0f, 0.0f };
	UpdateShaderConstantBuffer(constBufPS_);
	SetShaderConstantBuffer(constBufPS_, DX_SHADERTYPE_PIXEL, CONSTANT_BUF_SLOT_PS);

	// 元のブレンド設定を覚えておく
	const int matNum = MV1GetMaterialNum(modelId);
	std::vector<std::pair<int, int>> prevBlend;
	prevBlend.reserve(matNum);
	for (int i = 0; i < matNum; i++)
	{
		prevBlend.emplace_back(
			MV1GetMaterialDrawBlendMode(modelId, i),
			MV1GetMaterialDrawBlendParam(modelId, i));
	}

	// 加算合成で重ねる。深度は比べるだけで書き込まない
	MV1SetMaterialDrawBlendModeAll(modelId, DX_BLENDMODE_ADD);
	MV1SetMaterialDrawBlendParamAll(modelId, 255);
	MV1SetWriteZBuffer(modelId, FALSE);

	MV1SetUseOrigShader(TRUE);
	SetUseTextureToShader(0, -1);
	SetUsePixelShader(shaderPS_);

	// モデルの部分(トライアングルリスト)ごとに、頂点の種類に合うシェーダーで描く
	const int listNum = MV1GetTriangleListNum(modelId);
	for (int i = 0; i < listNum; i++)
	{
		const int vs = GetShaderVS(MV1GetTriangleListVertexType(modelId, i));
		if (vs == -1) continue;

		SetUseVertexShader(vs);
		MV1DrawTriangleList(modelId, i);
	}

	// 元に戻す
	SetUseVertexShader(-1);
	SetUsePixelShader(-1);
	MV1SetUseOrigShader(FALSE);

	MV1SetWriteZBuffer(modelId, TRUE);
	for (int i = 0; i < matNum; i++)
	{
		MV1SetMaterialDrawBlendMode(modelId, i, prevBlend[i].first);
		MV1SetMaterialDrawBlendParam(modelId, i, prevBlend[i].second);
	}
}
