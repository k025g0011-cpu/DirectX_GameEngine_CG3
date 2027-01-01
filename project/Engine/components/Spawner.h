#pragma once

#include <cstdint>
#include <string>

#include "Component.h"

// Model はポインタで持つだけなので前方宣言で足りる
class Model;

// ════════════════════════════════════════════════════════════════════
// 一定間隔でオブジェクトを作り続けるコンポーネント
//   実行中の生成が正しく動くかを確かめるための見本でもある
//   ・作ったものには Lifetime を付けるので、勝手に消える
//   ・作った順に円周へ並べるので、増減が目で分かる
// ════════════════════════════════════════════════════════════════════
class Spawner : public Component {
public:
	/// <summary>生成物に使うモデルと、作る間隔を指定して作る</summary>
	/// <param name="model">生成物の見た目。ModelManager が所有している</param>
	/// <param name="interval">何秒ごとに作るか</param>
	explicit Spawner(Model* model = nullptr, float interval = 1.0f)
		: model_(model), interval_(interval) {}

	// ───── Component の実装 ─────
	void Initialize() override;
	void Update() override;
	void DrawInspector() override;
	void DrawGizmos(PrimitiveDrawer& drawer) const override;
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "Spawner"; }

private:
	/// <summary>1個作る</summary>
	void Spawn();

	// 生成物に持たせるモデル（所有していない）
	Model* model_ = nullptr;

	// いまのモデルが ModelManager に登録されているキー
	//   MeshRenderer と同じ扱い。Model* は保存できないのでこちらを持つ
	std::string modelKey_;

	float interval_ = 1.0f;        // 何秒ごとに作るか
	float timer_ = 0.0f;           // 前回作ってからの経過
	float spawnLifetime_ = 3.0f;   // 生成物の寿命
	float radius_ = 2.0f;          // 中心から何メートル離して置くか
	float spawnScale_ = 0.3f;      // 生成物の大きさ（モデルの元の大きさへの倍率）

	// 作った総数。並べる角度と、確認の表示に使う
	uint32_t spawnCount_ = 0;
};