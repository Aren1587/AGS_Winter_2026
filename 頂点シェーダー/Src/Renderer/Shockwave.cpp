#include <cmath>
#include <algorithm>
#include "../Application.h"
#include "../Common/Vector2.h"
#include "PixelMaterial.h"
#include "PixelRenderer.h"
#include "Shockwave.h"

namespace
{
	// 全体
	constexpr int   TOTAL_FRAME = 42;          // エフェクト全体の長さ

	// 空間の歪みリング
	constexpr int   RING_FRAME = 38;           // リングが広がりきるまで
	constexpr float RING_MAX_RADIUS = 0.42f;   // 最大半径(画面の高さ = 1)
	constexpr float RING_THICK_START = 0.03f;  // 出始めの太さ
	constexpr float RING_THICK_END = 0.09f;    // 広がりきった時の太さ
	constexpr float RING_STRENGTH = 0.035f;    // 歪みの強さ(UV)
	constexpr float RING_RIM = 0.45f;          // 縁の光
	constexpr float RING_CHROMA = 1.0f;        // 色ずれ

	// 閃光
	constexpr int   FLASH_FRAME = 12;
	constexpr float FLASH_GLOW_RADIUS = 110.0f;  // 光の玉の半径(画面ピクセル)
	constexpr float FLASH_STREAK_LEN = 320.0f;   // 横に伸びる光の筋の長さ(片側)
	constexpr unsigned int FLASH_COLOR = 0x3C78FF;
	constexpr unsigned int SCREEN_TINT = 0x2048C0;

	// 稲妻
	constexpr int   BOLT_FRAME = 28;           // 稲妻が出ている時間
	constexpr int   BOLT_REMAKE = 2;           // 何フレームごとに形を作り直すか
	constexpr int   BOLT_NUM = 4;
	constexpr int   BOLT_SEG = 7;              // 折れ線の分割数
	constexpr float BOLT_LEN_MIN = 60.0f;
	constexpr float BOLT_LEN_MAX = 180.0f;
	constexpr float BOLT_JITTER = 18.0f;       // ギザギザの振れ幅
	constexpr unsigned int BOLT_COLOR = 0x6EB4FF;

	// 火花
	constexpr int   SPARK_NUM = 48;
	constexpr float SPARK_SPEED_MIN = 5.0f;
	constexpr float SPARK_SPEED_MAX = 17.0f;
	constexpr float SPARK_DRAG = 0.9f;         // 毎フレームの減速
	constexpr int   SPARK_LIFE_MIN = 18;
	constexpr int   SPARK_LIFE_MAX = 34;
	constexpr float SPARK_TAIL = 2.0f;         // 尾の長さ(速度の何倍)
	constexpr unsigned int SPARK_COLOR = 0x80FFE8;

	float Rand01(void) { return GetRand(10000) / 10000.0f; }
	float RandRange(float a, float b) { return a + (b - a) * Rand01(); }

	float EaseOutCubic(float t)
	{
		float u = 1.0f - t;
		return 1.0f - u * u * u;
	}
}

Shockwave::Shockwave(void)
	:
	worldPos_(VGet(0, 0, 0)),
	frame_(-1)
{
	screenCopy_ = MakeScreen(Application::SCREEN_SIZE_X, Application::SCREEN_SIZE_Y, FALSE);

	material_ = std::make_unique<PixelMaterial>("Shockwave.cso", 2);
	material_->AddConstBuf({ 0.5f, 0.5f, 0.0f, RING_THICK_START });
	material_->AddConstBuf({ 0.0f, 1.0f, 0.0f, 0.0f });
	material_->AddTextureBuf(screenCopy_);
	material_->SetTextureAddress(PixelMaterial::TEXADDRESS::CLAMP);

	renderer_ = std::make_unique<PixelRenderer>(*material_);
	renderer_->MakeSquereVertex(
		Vector2(0, 0),
		Vector2(Application::SCREEN_SIZE_X, Application::SCREEN_SIZE_Y));
}

Shockwave::~Shockwave(void)
{
	DeleteGraph(screenCopy_);
}

void Shockwave::Start(const VECTOR& worldPos)
{
	worldPos_ = worldPos;
	frame_ = 0;

	// 火花をばらまく
	sparks_.clear();
	for (int i = 0; i < SPARK_NUM; i++)
	{
		float a = RandRange(0.0f, DX_TWO_PI_F);
		float s = RandRange(SPARK_SPEED_MIN, SPARK_SPEED_MAX);
		Spark sp;
		sp.x = 0.0f;
		sp.y = 0.0f;
		sp.vx = cosf(a) * s;
		sp.vy = sinf(a) * s;
		sp.lifeMax = SPARK_LIFE_MIN + GetRand(SPARK_LIFE_MAX - SPARK_LIFE_MIN);
		sp.life = sp.lifeMax;
		sparks_.push_back(sp);
	}

	bolts_.clear();
}

void Shockwave::Update(void)
{
	if (frame_ < 0) return;

	for (auto& sp : sparks_)
	{
		if (sp.life <= 0) continue;
		sp.x += sp.vx;
		sp.y += sp.vy;
		sp.vx *= SPARK_DRAG;
		sp.vy *= SPARK_DRAG;
		sp.life--;
	}

	if (++frame_ >= TOTAL_FRAME) frame_ = -1;
}

void Shockwave::Draw(void)
{
	if (frame_ < 0) return;

	// 中心の画面座標
	VECTOR sp = ConvWorldPosToScreenPos(worldPos_);
	if (sp.z <= 0.0f || sp.z >= 1.0f) return;   // カメラの後ろ
	const float cx = sp.x;
	const float cy = sp.y;

	// 稲妻の形を作り直す(ちらつかせる)
	if (frame_ < BOLT_FRAME && frame_ % BOLT_REMAKE == 0) MakeBolts(cx, cy);

	DrawDistortion(cx, cy);

	SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
	DrawFlash(cx, cy);
	DrawBolts();
	DrawSparks(cx, cy);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void Shockwave::MakeBolts(float cx, float cy)
{
	bolts_.clear();
	for (int i = 0; i < BOLT_NUM; i++)
	{
		float a = RandRange(0.0f, DX_TWO_PI_F);
		float len = RandRange(BOLT_LEN_MIN, BOLT_LEN_MAX);
		float dx = cosf(a), dy = sinf(a);
		float nx = -dy, ny = dx;   // 横ぶれの向き

		Bolt b;
		for (int s = 0; s <= BOLT_SEG; s++)
		{
			float t = (float)s / BOLT_SEG;
			float j = (s == 0) ? 0.0f : RandRange(-BOLT_JITTER, BOLT_JITTER);
			b.points.push_back(VGet(
				cx + dx * len * t + nx * j,
				cy + dy * len * t + ny * j,
				0.0f));
		}
		bolts_.push_back(b);
	}
}

void Shockwave::DrawDistortion(float cx, float cy)
{
	if (frame_ >= RING_FRAME) return;

	const float W = (float)Application::SCREEN_SIZE_X;
	const float H = (float)Application::SCREEN_SIZE_Y;
	const float t = (float)frame_ / RING_FRAME;   // 0 → 1
	const float fade = powf(1.0f - t, 1.5f);

	const float radius = RING_MAX_RADIUS * EaseOutCubic(t);
	const float thick = RING_THICK_START + (RING_THICK_END - RING_THICK_START) * t;

	material_->SetConstBuf(0, { cx / W, cy / H, radius, thick });
	material_->SetConstBuf(1, { RING_STRENGTH * fade, W / H, RING_RIM * fade, RING_CHROMA });

	// 今の画面をコピーして、それを歪ませて上書きする
	GetDrawScreenGraph(0, 0, (int)W, (int)H, screenCopy_);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	renderer_->Draw();
}

void Shockwave::DrawFlash(float cx, float cy)
{
	if (frame_ >= FLASH_FRAME) return;

	// 最初の2フレームで一気に膨らみ、その後しぼむ
	float grow = (std::min)(1.0f, (frame_ + 1) / 2.0f);
	float k = 1.0f - (float)frame_ / FLASH_FRAME;   // 1 → 0
	float s = grow * k;

	// 画面全体をうっすら青く
	SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(70 * k));
	DrawBox(0, 0, Application::SCREEN_SIZE_X, Application::SCREEN_SIZE_Y, SCREEN_TINT, TRUE);

	// 光の玉(外側ほど薄い)
	for (int i = 6; i >= 1; i--)
	{
		float r = FLASH_GLOW_RADIUS * s * i / 6.0f;
		SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(60 * k));
		DrawCircleAA(cx, cy, r, 32, FLASH_COLOR, TRUE);
	}

	// 横に伸びる光の筋
	SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(200 * k));
	DrawOvalAA(cx, cy, FLASH_STREAK_LEN * s, 5.0f * s + 1.0f, 32, FLASH_COLOR, TRUE);
	SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255 * k));
	DrawOvalAA(cx, cy, FLASH_STREAK_LEN * 0.6f * s, 1.5f * s + 0.5f, 32, 0xFFFFFF, TRUE);

	// 白い芯
	SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255 * k));
	DrawCircleAA(cx, cy, 22.0f * s, 24, 0xFFFFFF, TRUE);
}

void Shockwave::DrawBolts(void)
{
	if (frame_ >= BOLT_FRAME) return;

	float k = 1.0f - (float)frame_ / BOLT_FRAME;
	for (const auto& b : bolts_)
	{
		for (size_t i = 1; i < b.points.size(); i++)
		{
			const VECTOR& p0 = b.points[i - 1];
			const VECTOR& p1 = b.points[i];
			SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(140 * k));
			DrawLineAA(p0.x, p0.y, p1.x, p1.y, BOLT_COLOR, 5.0f);
			SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255 * k));
			DrawLineAA(p0.x, p0.y, p1.x, p1.y, 0xFFFFFF, 1.5f);
		}
	}
}

void Shockwave::DrawSparks(float cx, float cy)
{
	for (const auto& sp : sparks_)
	{
		if (sp.life <= 0) continue;
		float k = (float)sp.life / sp.lifeMax;
		float x = cx + sp.x;
		float y = cy + sp.y;
		SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255 * k));
		DrawLineAA(x, y, x - sp.vx * SPARK_TAIL, y - sp.vy * SPARK_TAIL, SPARK_COLOR, 2.0f);
	}
}
