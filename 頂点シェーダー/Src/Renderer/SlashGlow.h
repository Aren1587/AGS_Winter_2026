#pragma once
#include <DxLib.h>

// 斬撃ラインが敵の体を横切る部分だけを光らせる
// (敵モデルをもう一度、専用シェーダーと加算合成で重ね描きする)
class SlashGlow
{
public:

	SlashGlow(void);
	~SlashGlow(void);

	// origin/normal : 切断面
	// center        : 光の中心(敵の上の点)
	// lineDir       : 線の向き
	// halfLength    : 線の半分の長さ
	void Draw(int modelId, const VECTOR& origin, const VECTOR& normal,
		const VECTOR& center, const VECTOR& lineDir, float halfLength);

private:

	// 頂点の種類ごとの頂点シェーダー
	int shaderVS1Frame_;
	int shaderVS4Frame_;
	int shaderVS8Frame_;

	// ピクセルシェーダーと定数バッファ
	int shaderPS_;
	int constBufPS_;

	// トライアングルリストの頂点の種類に合う頂点シェーダー(無ければ -1)
	int GetShaderVS(int vertexType) const;
};
