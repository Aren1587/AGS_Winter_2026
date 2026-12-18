#pragma once
#include <memory>
#include <map>
#include "Common/Transform.h"
class ResourceManager;
class WarpStar;
class Metal;
class Rim;
class Water;
class Gate;
class Planet;
class Player;

class Stage
{

public:

	// ステージの切り替え間隔
	static constexpr float TIME_STAGE_CHANGE = 1.0f;

	// ステージ名
	enum class NAME
	{
		MAIN_PLANET,
		FALL_PLANET,
		FLAT_PLANET_BASE,
		FLAT_PLANET_ROT01,
		FLAT_PLANET_ROT02,
		FLAT_PLANET_ROT03,
		FLAT_PLANET_ROT04,
		FLAT_PLANET_FIXED01,
		FLAT_PLANET_FIXED02,
		PLANET10,
		LAST_STAGE,
		SPECIAL_STAGE,
		MACHINE_CITY,
	};

	// 移動できる範囲(機械都市の外周)の内側に位置を押し戻す
	// radius : 対象の半径。外周からこの分だけ内側に収める
	static VECTOR ClampToArea(const VECTOR& pos, float radius);

	// コンストラクタ
	Stage(Player& player);

	// デストラクタ
	~Stage(void);

	void Init(void);
	void Update(void);
	void Draw(void);

	// ステージ変更
	void ChangeStage(NAME type);

	// 対象ステージを取得
	std::weak_ptr<Planet> GetPlanet(NAME type);

private:

	// シングルトン参照
	ResourceManager& resMng_;

	Player& player_;

	// ステージアクティブになっている惑星の情報
	NAME activeName_;
	std::weak_ptr<Planet> activePlanet_;

	// 惑星
	std::map<NAME, std::shared_ptr<Planet>> planets_;

	// 空のPlanet
	std::shared_ptr<Planet> nullPlanet = nullptr;

	float step_;

	// 機械都市の当たり判定用モデル(描画はしない)
	Transform cityColTrans_;

	// 最初の惑星
	void MakeMainStage(void);

	// 機械都市
	void MakeMachineCityStage(void);
};
