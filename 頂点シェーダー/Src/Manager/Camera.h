#pragma once
#include <DxLib.h>
#include "../Common/Quaternion.h"
class Transform;

class Camera
{

public:

	// カメラスピード(度)
	static constexpr float SPEED = 1.0f;

	// カメラクリップ：NEAR
	static constexpr float CAMERA_NEAR = 10.0f;

	// カメラクリップ：NEAR
	static constexpr float CAMERA_FAR = 30000.0f;

	// カメラの初期座標
	static constexpr VECTOR DEFAULT_CAMERA_POS = { 0.0f, 100.0f, -500.0f };

	// 追従位置からカメラ位置までの相対座標
	static constexpr VECTOR LOCAL_F2C_POS = { 0.0f, 50.0f, -400.0f };

	// 追従位置から注視点までの相対座標
	static constexpr VECTOR LOCAL_F2T_POS = { 0.0f, 0.0f, 500.0f };

	// カメラのX回転上限度角
	static constexpr float LIMIT_X_UP_RAD = 40.0f * (DX_PI_F / 180.0f);
	static constexpr float LIMIT_X_DW_RAD = 15.0f * (DX_PI_F / 180.0f);

	// カメラが追従対象より低くなれる最小高度(地面突き抜け防止)
	static constexpr float CAMERA_MIN_HEIGHT = 20.0f;

	// 肩越し時の追従位置からカメラ位置までの相対座標(右に寄せて近づける)
	static constexpr VECTOR SHOULDER_F2C_POS = { 80.0f, 90.0f, -180.0f };

	// 肩越し時の追従位置から注視点までの相対座標(右に寄せる)
	static constexpr VECTOR SHOULDER_F2T_POS = { 80.0f, 40.0f, 500.0f };

	// 肩越しへの切り替え速度(1フレームあたりのブレンド量)
	static constexpr float SHOULDER_BLEND_SPEED = 0.15f;

	// ---- 開幕演出(顔アップ → プレイ視点) ----
	// プレイヤーのローカル座標でのカメラ位置(右斜め前・顔の高さ)
	static constexpr VECTOR INTRO_F2C_POS = { 60.0f, 120.0f, 90.0f };
	// プレイヤーのローカル座標での注視点(顔)
	static constexpr VECTOR INTRO_F2T_POS = { 0.0f, 115.0f, 0.0f };
	// 顔アップで止まっている時間(秒)
	static constexpr float INTRO_HOLD_TIME = 1.0f;
	// プレイ視点へ移動する時間(秒)
	static constexpr float INTRO_MOVE_TIME = 2.5f;

	// カメラモード
	enum class MODE
	{
		NONE,
		FIXED_POINT,
		FOLLOW,
		SELF_SHOT
	};

	Camera(void);
	~Camera(void);

	void Init(void);
	void Update(void);
	void SetBeforeDraw(void);
	void Draw(void);

	// カメラ位置
	VECTOR GetPos(void) const;
	// カメラの操作角度
	VECTOR GetAngles(void) const;
	// カメラの注視点
	VECTOR GetTargetPos(void) const;

	// カメラ角度
	Quaternion GetQuaRot(void) const;
	// X回転を抜いたカメラ角度
	Quaternion GetQuaRotOutX(void) const;
	// カメラの前方方向
	VECTOR GetForward(void) const;

	// 肩越しブレンド率(0.0f:通常 〜 1.0f:肩越し)
	float GetShoulderRate(void) const { return shoulderRate_; }

	// カメラモードの変更
	void ChangeMode(MODE mode);

	// 追従対象の設定
	void SetFollow(const Transform* follow);

	// 肩越しカメラのON/OFF
	void SetShoulder(bool isShoulder) { isShoulder_ = isShoulder; }

	// 回転入力のロック（ポーズ中に使用）
	void SetRotLocked(bool locked) { rotLocked_ = locked; }

	// 開幕演出の開始(FOLLOWモードで使用)
	void StartIntro(void);

	// 開幕演出中か
	bool IsIntro(void) const { return isIntro_; }

	// 開幕演出のカメラ移動の進行度(0:顔アップ中 〜 1:プレイ視点到着)
	float GetIntroProgress(void) const
	{
		float t = (introTime_ - INTRO_HOLD_TIME) / INTRO_MOVE_TIME;
		return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
	}

private:

	// カメラが追従対象とするTransform
	const Transform* followTransform_;

	// カメラモード
	MODE mode_;

	// カメラの位置
	VECTOR pos_;

	// カメラ角度(rad)
	VECTOR angles_;

	// X軸回転が無い角度
	Quaternion rotOutX_;

	// カメラ角度
	Quaternion rot_;

	// 注視点
	VECTOR targetPos_;

	// カメラの上方向
	VECTOR cameraUp_;

	// 肩越しカメラ中か
	bool isShoulder_;

	// 肩越しブレンド率(0.0f:通常 〜 1.0f:肩越し)
	float shoulderRate_;

	// 回転入力ロックフラグ
	bool rotLocked_;

	// 開幕演出中フラグ
	bool isIntro_;

	// 開幕演出の経過時間(秒)
	float introTime_;

	// 開幕演出の更新(SyncFollow後の位置に向けて補間する)
	void UpdateIntro(void);

	// カメラを初期位置に戻す
	void SetDefault(void);

	// 追従対象との位置同期を取る
	void SyncFollow(void);

	// カメラ操作
	void ProcessRot(void);

	// モード別更新ステップ
	void SetBeforeDrawFixedPoint(void);
	void SetBeforeDrawFollow(void);
	void SetBeforeDrawSelfShot(void);

};

