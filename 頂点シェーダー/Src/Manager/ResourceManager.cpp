#include <algorithm>
#include <DxLib.h>
#include "../Application.h"
#include "Resource.h"
#include "ResourceManager.h"

ResourceManager* ResourceManager::instance_ = nullptr;

void ResourceManager::CreateInstance(void)
{
	if (instance_ == nullptr)
	{
		instance_ = new ResourceManager();
	}
	instance_->Init();
}

ResourceManager& ResourceManager::GetInstance(void)
{
	return *instance_;
}

void ResourceManager::Init(void)
{
	// 推奨しませんが、どうしても使いたい方は
	using RES = Resource;
	using RES_T = RES::TYPE;
	static std::string PATH_IMG = Application::PATH_IMAGE;
	static std::string PATH_MDL = Application::PATH_MODEL;
	static std::string PATH_EFF = Application::PATH_EFFECT;

	std::unique_ptr<Resource> res;

	// タイトル画像
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "Title.png");
	resourcesMap_.emplace(SRC::TITLE, std::move(res));

	// PushSpace
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "PushSpace.png");
	resourcesMap_.emplace(SRC::PUSH_SPACE, std::move(res));

	// 吹き出し
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "SpeechBalloon.png");
	resourcesMap_.emplace(SRC::SPEECH_BALLOON, std::move(res));
	
	// プレイヤー
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Player/Player.mv1");
	resourcesMap_.emplace(SRC::PLAYER, std::move(res));

	// プレイヤー影
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "Shadow.png");
	resourcesMap_.emplace(SRC::PLAYER_SHADOW, std::move(res));

	// スカイドーム
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "SkyDome/SkyDome.mv1");
	resourcesMap_.emplace(SRC::SKY_DOME, std::move(res));

	// 最初の惑星
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Planet/MainPlanet.mv1");
	resourcesMap_.emplace(SRC::MAIN_PLANET, std::move(res));

	// 落とし穴の惑星
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Planet/FallPlanet.mv1");
	resourcesMap_.emplace(SRC::FALL_PLANET, std::move(res));

	// 平坦な惑星01
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Planet/FlatPlanet01.mv1");
	resourcesMap_.emplace(SRC::FLAT_PLANET_01, std::move(res));

	// 平坦な惑星02
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Planet/FlatPlanet02.mv1");
	resourcesMap_.emplace(SRC::FLAT_PLANET_02, std::move(res));

	// 最後の惑星
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Planet/LastPlanet.mv1");
	resourcesMap_.emplace(SRC::LAST_PLANET, std::move(res));

	// 特別な惑星
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Planet/RoadPlanet.mv1");
	resourcesMap_.emplace(SRC::SPECIAL_PLANET, std::move(res));

	// 機械都市(見た目)
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Planet/MachineCity/MachineCity.mv1");
	resourcesMap_.emplace(SRC::MACHINE_CITY, std::move(res));

	// 機械都市(当たり判定用)
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Planet/MachineCity/MachineCityCol.mv1");
	resourcesMap_.emplace(SRC::MACHINE_CITY_COL, std::move(res));

	// 足煙
	res = std::make_unique<RES>(RES_T::EFFEKSEER, PATH_EFF + "Smoke/Smoke.efkefc");
	resourcesMap_.emplace(SRC::FOOT_SMOKE, std::move(res));

	// ワープスターモデル
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Star/star.mv1");
	resourcesMap_.emplace(SRC::WARP_STAR, std::move(res));

	// ワープスター用回転エフェクト
	res = std::make_unique<RES>(RES_T::EFFEKSEER, PATH_EFF + "StarDust/StarDust.efkefc");
	resourcesMap_.emplace(SRC::WARP_STAR_ROT_EFF, std::move(res));

	// ワープの軌跡線
	res = std::make_unique<RES>(RES_T::EFFEKSEER, PATH_EFF + "Warp/WarpOrbit.efkefc");
	resourcesMap_.emplace(SRC::WARP_ORBIT, std::move(res));

	// ブラックホール
	res = std::make_unique<RES>(RES_T::EFFEKSEER, PATH_EFF + "BlackHole/BlackHole.efkefc");
	resourcesMap_.emplace(SRC::BLACK_HOLE, std::move(res));

	// ゴール
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "GoalStar/GoalStar.mv1");
	resourcesMap_.emplace(SRC::GOAL_STAR, std::move(res));

	// Clear
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "Congratulations.png");
	resourcesMap_.emplace(SRC::CLEAR, std::move(res));

	// タンク
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Tank/Body.mv1");
	resourcesMap_.emplace(SRC::TANK_BODY, std::move(res));
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Tank/Wheel.mv1");
	resourcesMap_.emplace(SRC::TANK_WHEEL, std::move(res));
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Tank/Barrel.mv1");
	resourcesMap_.emplace(SRC::TANK_BARREL, std::move(res));

	// 月
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Moon/Moon.mv1");
	resourcesMap_.emplace(SRC::MOON, std::move(res));

	// 盾
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Metal/Shield.mv1");
	resourcesMap_.emplace(SRC::SHIELD, std::move(res));

	// 斧
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Metal/Axe.mv1");
	resourcesMap_.emplace(SRC::AXE, std::move(res));

	// 水
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Water/WaterWaveCube.mv1");
	resourcesMap_.emplace(SRC::WATER, std::move(res));

	// ゲート
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Gate/GateMist.mv1");
	resourcesMap_.emplace(SRC::GATE, std::move(res));

	// ゲート
	res = std::make_unique<RES>(RES_T::IMG, PATH_MDL + "Gate/Noise2.png");
	resourcesMap_.emplace(SRC::NOISE, std::move(res));

	// 敵
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Enemy/Enemy.mv1");
	resourcesMap_.emplace(SRC::ENEMY, std::move(res));

	// 敵のアニメーション(全ての敵で共有する)
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Enemy/Idle.mv1");
	resourcesMap_.emplace(SRC::ENEMY_ANIM_IDLE, std::move(res));
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Enemy/Running.mv1");
	resourcesMap_.emplace(SRC::ENEMY_ANIM_RUN, std::move(res));
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Enemy/Punching.mv1");
	resourcesMap_.emplace(SRC::ENEMY_ANIM_PUNCH, std::move(res));
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Enemy/Fight_Idle.mv1");
	resourcesMap_.emplace(SRC::ENEMY_ANIM_FIGHT_IDLE, std::move(res));
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Enemy/Flinch.mv1");
	resourcesMap_.emplace(SRC::ENEMY_ANIM_FLINCH, std::move(res));

	// 剣
	res = std::make_unique<RES>(RES_T::MODEL, PATH_MDL + "Sword/Sword.mv1");
	resourcesMap_.emplace(SRC::SWORD, std::move(res));

	// ゲート
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "gun_syoujun_scope.png");
	resourcesMap_.emplace(SRC::LOCKON, std::move(res));

	// 切断面
	res = std::make_unique<RES>(RES_T::IMG, PATH_IMG + "CutSection.png");
	resourcesMap_.emplace(SRC::CUT_SECTION, std::move(res));

	// Enemy texture (Enemy.mv1 cannot resolve its own texture path)
	res = std::make_unique<RES>(RES_T::IMG, PATH_MDL + "Enemy/humanoid_mech_mixamo.fbm/mech_basecolor.png");
	resourcesMap_.emplace(SRC::ENEMY_TEX, std::move(res));

	// Player texture (Player.mv1 cannot resolve its own texture path)
	res = std::make_unique<RES>(RES_T::IMG, PATH_MDL + "Player/leather+jacketed+man+3d+model_basecolor.jpg");
	resourcesMap_.emplace(SRC::PLAYER_TEX, std::move(res));
}

void ResourceManager::Release(void)
{
	for (auto& p : loadedMap_)
	{
		p.second.Release();
	}

	loadedMap_.clear();
}

void ResourceManager::Destroy(void)
{
	Release();
	resourcesMap_.clear();
	delete instance_;
}

const Resource& ResourceManager::Load(SRC src)
{
	Resource& res = _Load(src);
	if (res.type_ == Resource::TYPE::NONE)
	{
		return dummy_;
	}
	return res;
}

int ResourceManager::LoadModelDuplicate(SRC src)
{
	Resource& res = _Load(src);
	if (res.type_ == Resource::TYPE::NONE)
	{
		return -1;
	}

	int duId = MV1DuplicateModel(res.handleId_);
	res.duplicateModelIds_.push_back(duId);

	return duId;
}

void ResourceManager::DeleteModelDuplicate(SRC src, int modelId)
{
	if (modelId == -1)
	{
		return;
	}

	// ロード済みのリソースに登録されている複製だけを解放する
	// (シーン切り替えの Release で解放済みなら何もしない)
	const auto& lPair = loadedMap_.find(src);
	if (lPair == loadedMap_.end())
	{
		return;
	}

	auto& ids = lPair->second.duplicateModelIds_;
	auto it = std::find(ids.begin(), ids.end(), modelId);
	if (it == ids.end())
	{
		return;
	}

	MV1DeleteModel(modelId);
	ids.erase(it);
}

ResourceManager::ResourceManager(void)
{
}

Resource& ResourceManager::_Load(SRC src)
{
	// ロード済みチェック
	const auto& lPair = loadedMap_.find(src);
	if (lPair != loadedMap_.end())
	{
		return lPair->second;
	}

	// リソース登録チェック
	const auto& rPair = resourcesMap_.find(src);
	if (rPair == resourcesMap_.end())
	{
		// 登録されていない
		return dummy_;
	}

	// ロード処理
	rPair->second->Load();

	// 念のためコピーコンストラクタ
	loadedMap_.emplace(src, *rPair->second);

	return *rPair->second;
}
