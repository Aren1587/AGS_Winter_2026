#include <algorithm>
#include <math.h>
#include <DxLib.h>
#include <EffekseerForDXLib.h>
#include "../Utility/AsoUtility.h"
#include "../Manager/InputManager.h"
#include "../Object/Common/Transform.h"
#include "PadInput.h"
#include "SceneManager.h"
#include "Camera.h"

Camera::Camera(void)
{
	angles_ = VECTOR();
	cameraUp_ = VECTOR();
	mode_ = MODE::NONE;
	pos_ = AsoUtility::VECTOR_ZERO;
	targetPos_ = AsoUtility::VECTOR_ZERO;
	followTransform_ = nullptr;
	isShoulder_ = false;
	shoulderRate_ = 0.0f;
	rotLocked_ = false;
	isIntro_ = false;
	introTime_ = 0.0f;
}

Camera::~Camera(void)
{
}

void Camera::Init(void)
{

	ChangeMode(MODE::FIXED_POINT);

}

void Camera::Update(void)
{
}

void Camera::SetBeforeDraw(void)
{
	// クリップ距離を設定する(SetDrawScreenでリセットされる)
	SetCameraNearFar(CAMERA_NEAR, CAMERA_FAR);

	switch (mode_)
	{
	case Camera::MODE::FIXED_POINT:
		SetBeforeDrawFixedPoint();
		break;
	case Camera::MODE::FOLLOW:
		SetBeforeDrawFollow();
		break;
	}

	// カメラの設定(位置と注視点による制御)
	SetCameraPositionAndTargetAndUpVec(
		pos_, 
		targetPos_, 
		cameraUp_
	);

	// DXライブラリのカメラとEffekseerのカメラを同期する。
	Effekseer_Sync3DSetting();
}

void Camera::Draw(void)
{
}

void Camera::SetFollow(const Transform* follow)
{
	followTransform_ = follow;
}

VECTOR Camera::GetPos(void) const
{
	return pos_;
}

VECTOR Camera::GetAngles(void) const
{
	return angles_;
}

VECTOR Camera::GetTargetPos(void) const
{
	return targetPos_;
}

Quaternion Camera::GetQuaRot(void) const
{
	return rot_;
}

Quaternion Camera::GetQuaRotOutX(void) const
{
	return rotOutX_;
}

VECTOR Camera::GetForward(void) const
{
	return VNorm(VSub(targetPos_, pos_));
}

void Camera::ChangeMode(MODE mode)
{
	// カメラの初期設定
	SetDefault();

	// カメラモードの変更
	mode_ = mode;

	// 変更時の初期化処理
	switch (mode_)
	{
	case Camera::MODE::FIXED_POINT:
		break;
	case Camera::MODE::FOLLOW:
		break;
	}
}

void Camera::SetDefault(void)
{
	// カメラの初期設定
	pos_ = DEFAULT_CAMERA_POS;

	// 注視点
	targetPos_ = AsoUtility::VECTOR_ZERO;

	// カメラの上方向
	cameraUp_ = AsoUtility::DIR_U;

	angles_.x = AsoUtility::Deg2RadF(30.0f);
	angles_.y = 0.0f;
	angles_.z = 0.0f;

	rot_ = Quaternion();
}

void Camera::SyncFollow(void)
{
	// 肩越しブレンド率の更新
	float goal = isShoulder_ ? 1.0f : 0.0f;
	if (shoulderRate_ < goal)
	{
		shoulderRate_ = (std::min)(shoulderRate_ + SHOULDER_BLEND_SPEED, goal);
	}
	else if (shoulderRate_ > goal)
	{
		shoulderRate_ = (std::max)(shoulderRate_ - SHOULDER_BLEND_SPEED, goal);
	}

	// 通常と肩越しの相対座標を補間
	auto lerpVec = [](const VECTOR& a, const VECTOR& b, float t) {
		return VAdd(a, VScale(VSub(b, a), t));
		};
	VECTOR f2c = lerpVec(LOCAL_F2C_POS, SHOULDER_F2C_POS, shoulderRate_);
	VECTOR f2t = lerpVec(LOCAL_F2T_POS, SHOULDER_F2T_POS, shoulderRate_);

	// 同期先の位置
	VECTOR pos = followTransform_->pos;

	rotOutX_ = Quaternion::AngleAxis(angles_.y, AsoUtility::AXIS_Y);
	rot_ = rotOutX_.Mult(Quaternion::AngleAxis(angles_.x, AsoUtility::AXIS_X));

	VECTOR localPos;

	// 注視点
	localPos = rotOutX_.PosAxis(f2t);
	targetPos_ = VAdd(pos, localPos);

	// カメラ位置
	localPos = rot_.PosAxis(f2c);
	pos_ = VAdd(pos, localPos);

	cameraUp_ = AsoUtility::DIR_U;

	// カメラが地面を突き抜けないように最低高度を保持
	const float minY = followTransform_->pos.y + CAMERA_MIN_HEIGHT;
	if (pos_.y < minY)
	{
		pos_.y = minY;
	}
}

void Camera::ProcessRot(void)
{
	// ポーズ中と斬撃モード(肩越し)中は視点を回転させない
	if (rotLocked_ || isShoulder_) return;

	auto& ins = InputManager::GetInstance();

	// カメラ回転
	if (ins.IsNew(KEY_INPUT_RIGHT))
	{
		// 右回転
		angles_.y += AsoUtility::Deg2RadF(2.0f);
	}
	if (ins.IsNew(KEY_INPUT_LEFT))
	{
		// 左回転
		angles_.y += AsoUtility::Deg2RadF(-2.0f);
	}

	// 上回転
	if (ins.IsNew(KEY_INPUT_UP))
	{
		angles_.x += AsoUtility::Deg2RadF(2.0f);
		if (angles_.x > LIMIT_X_UP_RAD)
		{
			angles_.x = LIMIT_X_UP_RAD;
		}
	}

	// 下回転
	if (ins.IsNew(KEY_INPUT_DOWN))
	{
		angles_.x += AsoUtility::Deg2RadF(-2.0f);
		if (angles_.x < -LIMIT_X_DW_RAD)
		{
			angles_.x = -LIMIT_X_DW_RAD;
		}
	}

	// カメラ回転(右スティック)
	const float rx = PadInput::RStickX();
	const float ry = PadInput::RStickY();

	// 倒した量に比例して回す
	constexpr float PAD_ROT_SPEED_DEG = 2.0f;

	angles_.y += AsoUtility::Deg2RadF(rx * PAD_ROT_SPEED_DEG);
	angles_.x += AsoUtility::Deg2RadF(ry * PAD_ROT_SPEED_DEG);

	// 上下の制限(キーボードとパッドの両方にまとめて効かせる)
	if (angles_.x > LIMIT_X_UP_RAD)
	{
		angles_.x = LIMIT_X_UP_RAD;
	}
	if (angles_.x < -LIMIT_X_DW_RAD)
	{
		angles_.x = -LIMIT_X_DW_RAD;
	}
}

void Camera::SetBeforeDrawFixedPoint(void)
{
	// 何もしない
}

void Camera::SetBeforeDrawFollow(void)
{
	// カメラ操作(開幕演出中は操作させない)
	if (!isIntro_)
	{
		ProcessRot();
	}

	// 追従対象との相対位置を同期
	SyncFollow();

	// 開幕演出中は顔アップからプレイ視点へ補間
	if (isIntro_)
	{
		UpdateIntro();
	}
}

void Camera::StartIntro(void)
{
	isIntro_ = true;
	introTime_ = 0.0f;
}

void Camera::UpdateIntro(void)
{
	if (followTransform_ == nullptr)
	{
		isIntro_ = false;
		return;
	}

	introTime_ += SceneManager::GetInstance().GetDeltaTime();

	// 進行度(0:顔アップ ～ 1:プレイ視点)
	float t = (introTime_ - INTRO_HOLD_TIME) / INTRO_MOVE_TIME;
	t = (std::clamp)(t, 0.0f, 1.0f);
	// 始めと終わりをゆっくりに(スムーズステップ)
	t = t * t * (3.0f - 2.0f * t);

	const VECTOR base = followTransform_->pos;
	const Quaternion& rot = followTransform_->quaRot;

	// 開幕カメラ(プレイヤーの向き基準で右斜め前・顔の高さ)
	const VECTOR introPos = VAdd(base, rot.PosAxis(INTRO_F2C_POS));
	const VECTOR introTarget = VAdd(base, rot.PosAxis(INTRO_F2T_POS));

	// 顔を中心にぐるっと回り込むように、球座標で補間する
	const VECTOR pivot = introTarget;
	const VECTOR startOff = VSub(introPos, pivot);
	const VECTOR endOff = VSub(pos_, pivot);

	auto toSph = [](const VECTOR& v, float& yaw, float& pitch, float& dist) {
		dist = VSize(v);
		yaw = atan2f(v.x, v.z);
		pitch = asinf((std::clamp)(v.y / (std::max)(dist, 0.0001f), -1.0f, 1.0f));
		};
	float y0, p0, d0, y1, p1, d1;
	toSph(startOff, y0, p0, d0);
	toSph(endOff, y1, p1, d1);

	// ヨーは近い方向に回る
	float dy = y1 - y0;
	while (dy > DX_PI_F) dy -= DX_PI_F * 2.0f;
	while (dy < -DX_PI_F) dy += DX_PI_F * 2.0f;

	const float yaw = y0 + dy * t;
	const float pitch = p0 + (p1 - p0) * t;
	const float dist = d0 + (d1 - d0) * t;

	const VECTOR off = {
		dist * cosf(pitch) * sinf(yaw),
		dist * sinf(pitch),
		dist * cosf(pitch) * cosf(yaw)
	};
	pos_ = VAdd(pivot, off);

	// 注視点は直線補間
	targetPos_ = VAdd(introTarget, VScale(VSub(targetPos_, introTarget), t));

	// 演出終了
	if (introTime_ >= INTRO_HOLD_TIME + INTRO_MOVE_TIME)
	{
		isIntro_ = false;
	}
}

void Camera::SetBeforeDrawSelfShot(void)
{
}
