#pragma once
#include <memory>

class PixelMaterial;
class PixelRenderer;

// 斬撃モード中の画面の色(ポストエフェクト)
//  ・画面の色を抜いて、青の濃淡に置き換える
//  ・画面の端を濃い青に沈める
//  ・斬撃モードに入る/出るときは数フレームかけて切り替える
class BladeTint
{
public:

	BladeTint(void);
	~BladeTint(void);

	// 実時間で進める(ヒットストップ・スロー中も止めない)
	void Update(bool isBladeMode);

	// 3D(ステージ・敵・プレイヤー)を描いたあと、
	// 斬撃の光や火花を描く前に呼ぶ(光や火花は元の色のまま残す)
	void Draw(void);

private:

	std::unique_ptr<PixelMaterial> material_;
	std::unique_ptr<PixelRenderer> renderer_;
	int screenCopy_;

	float rate_;   // 効き具合(0:通常 ～ 1:斬撃モード)
};
