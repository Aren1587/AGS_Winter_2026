#pragma once
#include <memory>
#include <vector>
#include <DxLib.h>

class PixelMaterial;
class PixelRenderer;

// ジャストシノギなどで出す衝撃波エフェクト
//  ・空間が歪むリング(ポストエフェクト)
//  ・中心の青白い閃光と横に伸びる光の筋
//  ・稲妻
//  ・外へ飛び散る火花
class Shockwave
{
public:

	Shockwave(void);
	~Shockwave(void);

	// worldPos から衝撃波を出す
	void Start(const VECTOR& worldPos);

	// 実時間で進める(スロー中も等速)
	void Update(void);

	// 3D描画のあと、UIの前に呼ぶ
	// (画面をコピーして歪ませ、その上に閃光・稲妻・火花を重ねる)
	void Draw(void);

	bool IsActive(void) const { return frame_ >= 0; }

private:

	struct Spark
	{
		float x, y;     // 中心からの位置(画面ピクセル)
		float vx, vy;   // 速度
		int   life;     // 残りフレーム
		int   lifeMax;
	};

	struct Bolt
	{
		std::vector<VECTOR> points;   // 画面座標の折れ線(z は未使用)
	};

	// 歪み用
	std::unique_ptr<PixelMaterial> material_;
	std::unique_ptr<PixelRenderer> renderer_;
	int screenCopy_;

	VECTOR worldPos_;
	int frame_;      // 経過フレーム(-1:停止中)

	std::vector<Spark> sparks_;
	std::vector<Bolt>  bolts_;

	void MakeBolts(float cx, float cy);

	void DrawDistortion(float cx, float cy);
	void DrawFlash(float cx, float cy);
	void DrawBolts(void);
	void DrawSparks(float cx, float cy);
};
