#include "Spawner.h"

#include <cmath>

#include "EngineContext.h"
#include "GameObject.h"
#include "GameTime.h"
#include "Lifetime.h"
#include "MeshRenderer.h"
#include "ModelManager.h"
#include "PrimitiveDrawer.h"
#include "Scene.h"
#include "InspectorWidgets.h"

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace {

	// 1個作るごとに進める角度（ラジアン）
	//   Spawn と DrawGizmos の両方で使うので、定数にして1箇所にまとめる
	constexpr float kAngleStep = 0.7f;

	// ギズモの色
	constexpr Vector4 kRingColor{ 0.9f, 0.7f, 0.2f, 1.0f };   // 出る範囲の円
	constexpr Vector4 kNextColor{ 0.2f, 0.9f, 0.5f, 1.0f };   // 次に出る場所

	// 円を何本の線分でつなぐか
	constexpr uint32_t kRingSegmentCount = 32;


}   // namespace

// ════════════════════════════════════════════════════════════════════
// 初期化
//   コンストラクタで Model を直接渡された場合、キーがまだ空
//   ここは owner_ が入ったあとなので、ModelManager に逆引きできる
// ════════════════════════════════════════════════════════════════════
void Spawner::Initialize() {

	if (model_ != nullptr && modelKey_.empty()) {
		modelKey_ = GetContext().modelManager->FindKey(model_);
	}
}

// ════════════════════════════════════════════════════════════════════
// 更新
//   Scene::Update() の ③ から呼ばれる
// ════════════════════════════════════════════════════════════════════
void Spawner::Update() {

	timer_ += GetContext().gameTime->GetDeltaTime();

	if (timer_ < interval_) {
		return;
	}

	//   0 に戻さず、超えたぶんだけ引く
	//     0 に戻すと、はみ出た時間が毎回捨てられて間隔が少しずつ延びる
	timer_ -= interval_;

	Spawn();
}

// ════════════════════════════════════════════════════════════════════
// 1個作る
//   ここが「実行中の生成」の本体
// ════════════════════════════════════════════════════════════════════
void Spawner::Spawn() {

	//   Scene::CreateGameObject を通って作られたなら必ず設定されている
	//     それ以外の作られ方は想定していないが、念のため確かめる
	Scene* scene = GetOwner()->GetScene();

	if (scene == nullptr) {
		return;
	}

	// ────────────────────────────────────────────────────────────────
	// 箱を作る
	//   この push_back で gameObjects_ が伸びる
	//   ③ は添字で回しているので、走査中に伸びても壊れない
	// ────────────────────────────────────────────────────────────────
	GameObject* spawned = scene->CreateGameObject("Spawned");

	// ────────────────────────────────────────────────────────────────
	// 位置を決める
	//   作った順に円周へ並べる。同じ場所に重ねると増減が分からないため
	// ────────────────────────────────────────────────────────────────
	const float angle = static_cast<float>(spawnCount_) * kAngleStep;

	Transform& transform = spawned->GetTransform();

	transform.translate = GetOwner()->GetTransform().translate;
	transform.translate.x += std::cos(angle) * radius_;
	transform.translate.z += std::sin(angle) * radius_;
	transform.scale = { spawnScale_, spawnScale_, spawnScale_ };

	// ───── 機能を足す ─────
	spawned->AddComponent<MeshRenderer>(model_);
	spawned->AddComponent<Lifetime>(spawnLifetime_);

	++spawnCount_;
}

// ════════════════════════════════════════════════════════════════════
// デバッグ線
//   PrimitiveDrawer は線を溜めるだけなので、ここで呼んでも描画先は変わらない
//   出すかどうかの判定は Editor が持っているので、ここでは確かめない
// ════════════════════════════════════════════════════════════════════
void Spawner::DrawGizmos(PrimitiveDrawer& drawer) const {

	const Vector3 center = GetOwner()->GetTransform().translate;

	// ────────────────────────────────────────────────────────────────
	// 出る範囲の円
	//   円を描く命令は無いので、短い線分を32本つないで円に見せる
	//   1周は 2π ラジアンなので、それを分割数で割った角度ずつ進める
	// ────────────────────────────────────────────────────────────────
	Vector3 previous{ center.x + radius_, center.y, center.z };

	for (uint32_t i = 1; i <= kRingSegmentCount; ++i) {

		const float angle = kPi * 2.0f
			* static_cast<float>(i) / static_cast<float>(kRingSegmentCount);

		const Vector3 current{
			center.x + std::cos(angle) * radius_,
			center.y,
			center.z + std::sin(angle) * radius_,
		};

		drawer.DrawLine3d(previous, current, kRingColor);

		//   次の線分の始点は、いまの終点
		previous = current;
	}

	// ────────────────────────────────────────────────────────────────
	// 次に出る場所に短い縦線を立てる
	//   Spawn が使うのと同じ式なので、見えている位置に必ず出る
	// ────────────────────────────────────────────────────────────────
	const float nextAngle = static_cast<float>(spawnCount_) * kAngleStep;

	const Vector3 nextPosition{
		center.x + std::cos(nextAngle) * radius_,
		center.y,
		center.z + std::sin(nextAngle) * radius_,
	};

	drawer.DrawLine3d(nextPosition,
		{ nextPosition.x, nextPosition.y + 0.5f, nextPosition.z }, kNextColor);
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void Spawner::DrawInspector() {
#ifdef USE_IMGUI

	//   MeshRenderer と同じ枠。アセットパネルからモデルを落とせる
	DrawModelSlot(GetContext(), model_, modelKey_);
	ImGui::Separator();

	ImGui::Text("作った数 : %u", spawnCount_);
	ImGui::Text("次まで   : %.2f 秒", interval_ - timer_);

	ImGui::DragFloat("間隔 (秒)", &interval_, 0.1f, 0.1f, 10.0f, "%.1f");
	ImGui::DragFloat("生成物の寿命 (秒)", &spawnLifetime_, 0.1f, 0.1f, 30.0f, "%.1f");
	ImGui::DragFloat("半径 (m)", &radius_, 0.1f, 0.0f, 20.0f, "%.1f");
	//   0 にすると見えなくなるので、下限は 0 より上にする
	ImGui::DragFloat("生成物の大きさ", &spawnScale_, 0.01f, 0.01f, 10.0f, "%.2f");

	//   パネルの描画は Scene::Update() の外なので、ここから作っても安全
	if (ImGui::Button("いま1個出す")) {
		Spawn();
	}

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
//   timer_ と spawnCount_ は書かない。どちらも動いた結果の値
// ════════════════════════════════════════════════════════════════════
void Spawner::Serialize(Json& out) const {

	out["model"] = modelKey_;
	out["interval"] = interval_;
	out["spawnLifetime"] = spawnLifetime_;
	out["radius"] = radius_;
	out["spawnScale"] = spawnScale_;
}

void Spawner::Deserialize(const Json& in) {

	const std::string key = in.value("model", modelKey_);

	if (Model* model = GetContext().modelManager->FindOrLoad(key)) {
		model_ = model;
		modelKey_ = key;
	}

	interval_ = in.value("interval", interval_);
	spawnLifetime_ = in.value("spawnLifetime", spawnLifetime_);
	radius_ = in.value("radius", radius_);
	spawnScale_ = in.value("spawnScale", spawnScale_);
}