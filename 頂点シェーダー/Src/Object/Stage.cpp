#include <vector>
#include <map>
#include <cmath>
#include <algorithm>
#include <DxLib.h>
#include "../Utility/AsoUtility.h"
#include "../Manager/SceneManager.h"
#include "../Manager/ResourceManager.h"
#include "Player.h"
#include "Planet.h"
#include "Common/Collider.h"
#include "Common/Transform.h"
#include "Stage.h"

namespace
{
	// 機械都市の置き場所(当たり判定モデルの地面 y=0 がプレイヤー初期位置の高さに来るようにする)
	constexpr VECTOR CITY_POS = { 0.0f, -30.0f, 0.0f };

	// 壁ぎりぎりで当たり判定モデルの壁と押し合わないよう、半径に足す余白
	constexpr float AREA_MARGIN = 5.0f;

	// 同じ頂点とみなす距離(参照メッシュでは同じ位置の頂点が重複するため)
	constexpr float AREA_SAME_POINT_DIST = 1.0f;

	// 移動できる範囲(XZ平面のワールド座標。中心から見た角度順に並んだ凸多角形)
	// MachineCityCol の外周の壁の上端の頂点から作る(空なら範囲制限なし)
	struct AreaPoint { float x; float z; };
	std::vector<AreaPoint> areaPoints;
	float areaCenterX = 0.0f;
	float areaCenterZ = 0.0f;

	// 当たり判定モデルの一番高い頂点(=外周の壁の上端)から移動範囲を作る
	void BuildArea(int colModel)
	{
		areaPoints.clear();

		MV1SetupReferenceMesh(colModel, -1, TRUE);
		MV1RefreshReferenceMesh(colModel, -1, TRUE);
		MV1_REF_POLYGONLIST ref = MV1GetReferenceMesh(colModel, -1, TRUE);
		if (ref.VertexNum <= 0)
		{
			MV1TerminateReferenceMesh(colModel, -1, TRUE);
			return;
		}

		float maxY = ref.Vertexs[0].Position.y;
		for (int i = 1; i < ref.VertexNum; i++)
		{
			maxY = (std::max)(maxY, ref.Vertexs[i].Position.y);
		}

		for (int i = 0; i < ref.VertexNum; i++)
		{
			const VECTOR& p = ref.Vertexs[i].Position;
			if (p.y < maxY - AREA_SAME_POINT_DIST) continue;

			bool isSame = false;
			for (const auto& a : areaPoints)
			{
				if (fabsf(a.x - p.x) < AREA_SAME_POINT_DIST && fabsf(a.z - p.z) < AREA_SAME_POINT_DIST)
				{
					isSame = true;
					break;
				}
			}
			if (!isSame) areaPoints.push_back({ p.x, p.z });
		}

		MV1TerminateReferenceMesh(colModel, -1, TRUE);

		if (areaPoints.size() < 3)
		{
			areaPoints.clear();
			return;
		}

		// 中心
		areaCenterX = 0.0f;
		areaCenterZ = 0.0f;
		for (const auto& a : areaPoints)
		{
			areaCenterX += a.x;
			areaCenterZ += a.z;
		}
		areaCenterX /= areaPoints.size();
		areaCenterZ /= areaPoints.size();

		// 凸多角形なので、中心から見た角度順に並べれば外周の順番になる
		std::sort(areaPoints.begin(), areaPoints.end(),
			[](const AreaPoint& l, const AreaPoint& r)
			{
				return atan2f(l.z - areaCenterZ, l.x - areaCenterX)
					< atan2f(r.z - areaCenterZ, r.x - areaCenterX);
			});
	}
}

Stage::Stage(Player& player)
	: resMng_(ResourceManager::GetInstance()), player_(player)
{
	activeName_ = NAME::MACHINE_CITY;
	step_ = 0.0f;
}

Stage::~Stage(void)
{
}

VECTOR Stage::ClampToArea(const VECTOR& pos, float radius)
{
	if (areaPoints.empty())
	{
		// 範囲が作れていなければ制限しない
		return pos;
	}

	const float keep = radius + AREA_MARGIN;
	VECTOR ret = pos;

	const int num = static_cast<int>(areaPoints.size());
	const float cx = areaCenterX;
	const float cz = areaCenterZ;

	// 凸多角形なので、各辺について「内側に keep 以上入っているか」を見て足りなければ押し戻す
	// (角では2辺に押されるので2周する)
	for (int loop = 0; loop < 2; loop++)
	{
		for (int i = 0; i < num; i++)
		{
			const AreaPoint& a = areaPoints[i];
			const AreaPoint& b = areaPoints[(i + 1) % num];
			const float ax = a.x;
			const float az = a.z;

			// 辺に垂直な向き
			float nx = -(b.z - a.z);
			float nz = (b.x - a.x);
			const float len = sqrtf(nx * nx + nz * nz);
			if (len <= 0.0f) continue;
			nx /= len;
			nz /= len;

			// 中心側を向くようにそろえる
			if ((cx - ax) * nx + (cz - az) * nz < 0.0f)
			{
				nx = -nx;
				nz = -nz;
			}

			const float dist = (ret.x - ax) * nx + (ret.z - az) * nz;
			if (dist < keep)
			{
				ret.x += nx * (keep - dist);
				ret.z += nz * (keep - dist);
			}
		}
	}

	return ret;
}

void Stage::Init(void)
{
	MakeMachineCityStage();

	step_ = -1.0f;
}

void Stage::Update(void)
{
	// 惑星
	for (const auto& s : planets_)
	{
		s.second->Update();
	}

}

void Stage::Draw(void)
{
	// 惑星
	for (const auto& s : planets_)
	{
		s.second->Draw();
	}
}

void Stage::ChangeStage(NAME type)
{
	activeName_ = type;

	// 対象のステージを取得する
	activePlanet_ = GetPlanet(activeName_);

	// ステージの当たり判定をプレイヤーに設定
	player_.ClearCollider();
	player_.AddCollider(activePlanet_.lock()->GetTransform().collider);

	step_ = TIME_STAGE_CHANGE;
}

std::weak_ptr<Planet> Stage::GetPlanet(NAME type)
{
	if (planets_.count(type) == 0)
	{
		return nullPlanet;
	}

	return planets_[type];
}

void Stage::MakeMainStage(void)
{

	// 最初の惑星
	//------------------------------------------------------------------------------
	Transform planetTrans;
	planetTrans.SetModel(
		resMng_.LoadModelDuplicate(ResourceManager::SRC::MAIN_PLANET));
	planetTrans.scl = AsoUtility::VECTOR_ONE;
	planetTrans.quaRot = Quaternion();
	planetTrans.pos = { 0.0f, -100.0f, 0.0f };

	// 当たり判定(コライダ)作成
	planetTrans.MakeCollider(Collider::TYPE::STAGE);

	planetTrans.Update();

	NAME name = NAME::MAIN_PLANET;
	std::shared_ptr<Planet> planet =
		std::make_shared<Planet>(
			name, Planet::TYPE::GROUND, planetTrans);
	planet->Init();
	planets_.emplace(name, std::move(planet));
	//------------------------------------------------------------------------------

}

void Stage::MakeMachineCityStage(void)
{

	// 機械都市
	//------------------------------------------------------------------------------

	// 当たり判定用モデル(地面・段差・外周の壁だけの軽いモデル。描画はしない)
	cityColTrans_.SetModel(
		resMng_.LoadModelDuplicate(ResourceManager::SRC::MACHINE_CITY_COL));
	cityColTrans_.scl = AsoUtility::VECTOR_ONE;
	cityColTrans_.quaRot = Quaternion();
	cityColTrans_.pos = CITY_POS;
	cityColTrans_.Update();
	cityColTrans_.MakeCollider(Collider::TYPE::STAGE);

	// 外周の壁から移動できる範囲を作る
	BuildArea(cityColTrans_.modelId);

	// 見た目のモデル
	Transform planetTrans;
	planetTrans.SetModel(
		resMng_.LoadModelDuplicate(ResourceManager::SRC::MACHINE_CITY));
	planetTrans.scl = AsoUtility::VECTOR_ONE;
	planetTrans.quaRot = Quaternion();
	planetTrans.pos = CITY_POS;
	planetTrans.Update();

	// 当たり判定は当たり判定用モデルのものを使う
	planetTrans.collider = cityColTrans_.collider;

	NAME name = NAME::MACHINE_CITY;
	std::shared_ptr<Planet> planet =
		std::make_shared<Planet>(
			name, Planet::TYPE::GROUND, planetTrans);
	planet->Init();
	planets_.emplace(name, std::move(planet));
	//------------------------------------------------------------------------------

}
