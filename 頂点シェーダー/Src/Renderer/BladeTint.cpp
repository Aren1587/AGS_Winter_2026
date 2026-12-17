#include <algorithm>
#include <DxLib.h>
#include "../Application.h"
#include "../Common/Vector2.h"
#include "PixelMaterial.h"
#include "PixelRenderer.h"
#include "BladeTint.h"

namespace
{
	constexpr int   FADE_IN_FRAME = 8;     // 斬撃モードに入るときの切り替え(フレーム)
	constexpr int   FADE_OUT_FRAME = 14;   // 出るときは少しゆっくり戻す

	constexpr float VIGNETTE = 0.85f;      // 端を暗くする強さ(0～1)
	constexpr float KEEP_COLOR = 0.12f;    // 元の色をどれだけ残すか(0～1)

	// 暗い所 → 明るい所 の色
	constexpr FLOAT4 DARK_COLOR = { 0.02f, 0.05f, 0.16f, 1.0f };
	constexpr FLOAT4 LIGHT_COLOR = { 0.70f, 0.88f, 1.00f, 1.0f };

	// 0～1 をなめらかにつなぐ(入りと終わりをゆっくりにする)
	float SmoothStep(float t)
	{
		return t * t * (3.0f - 2.0f * t);
	}
}

BladeTint::BladeTint(void)
	:
	rate_(0.0f)
{
	const int w = Application::SCREEN_SIZE_X;
	const int h = Application::SCREEN_SIZE_Y;

	screenCopy_ = MakeScreen(w, h, FALSE);

	material_ = std::make_unique<PixelMaterial>("BladeTint.cso", 3);
	material_->AddConstBuf({ 0.0f, (float)w / h, VIGNETTE, KEEP_COLOR });
	material_->AddConstBuf(DARK_COLOR);
	material_->AddConstBuf(LIGHT_COLOR);
	material_->AddTextureBuf(screenCopy_);
	material_->SetTextureAddress(PixelMaterial::TEXADDRESS::CLAMP);

	renderer_ = std::make_unique<PixelRenderer>(*material_);
	renderer_->MakeSquereVertex(Vector2(0, 0), Vector2(w, h));
}

BladeTint::~BladeTint(void)
{
	if (screenCopy_ != -1) DeleteGraph(screenCopy_);
}

void BladeTint::Update(bool isBladeMode)
{
	if (isBladeMode)
	{
		rate_ = (std::min)(1.0f, rate_ + 1.0f / FADE_IN_FRAME);
	}
	else
	{
		rate_ = (std::max)(0.0f, rate_ - 1.0f / FADE_OUT_FRAME);
	}
}

void BladeTint::Draw(void)
{
	// 通常の画面ならコピーもしない
	if (rate_ <= 0.0f) return;

	const int w = Application::SCREEN_SIZE_X;
	const int h = Application::SCREEN_SIZE_Y;

	material_->SetConstBuf(0, { SmoothStep(rate_), (float)w / h, VIGNETTE, KEEP_COLOR });

	// 今の画面をコピーして、色を変えて上書きする
	GetDrawScreenGraph(0, 0, w, h, screenCopy_);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	renderer_->Draw();
}
