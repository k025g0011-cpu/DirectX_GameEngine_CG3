#include "BoxCollider.h"

#include "GameObject.h"
#include "JsonUtility.h"
#include "PrimitiveDrawer.h"

#include "externals/nlohmann/json.hpp"

#include <string>


#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace {

	// 押し戻すコライダー（緑）。パーティクルの効果範囲（水色）と区別する
	constexpr Vector4 kSolidColor{ 0.2f, 1.0f, 0.4f, 1.0f };

	// 通知だけのコライダー（黄）
	//   見た目で区別できないと、「なぜすり抜けるのか」を調べる手間が増える
	constexpr Vector4 kTriggerColor{ 1.0f, 0.85f, 0.2f, 1.0f };

}   // namespace

// ════════════════════════════════════════════════════════════════════
// いまのワールド座標での箱
//   持ち主のワールド行列から、位置とスケールを取り出して作る
// ════════════════════════════════════════════════════════════════════
AABB BoxCollider::GetWorldAABB() const {

	const Matrix4x4 world = GetOwner()->GetWorldMatrix();

	//   行ベクトル規約なので、4行目が位置
	const Vector3 worldPosition{ world.m[3][0], world.m[3][1], world.m[3][2] };

	//   1〜3行目は X軸 / Y軸 / Z軸 の向き。その長さがスケールになる
	//     回転しても長さは変わらないので、回転が混ざっていても取り出せる
	const Vector3 worldScale{
		Length({ world.m[0][0], world.m[0][1], world.m[0][2] }),
		Length({ world.m[1][0], world.m[1][1], world.m[1][2] }),
		Length({ world.m[2][0], world.m[2][1], world.m[2][2] }),
	};

	//   ずれも大きさも、スケールぶん伸びる
	const Vector3 worldCenter{
		worldPosition.x + center_.x * worldScale.x,
		worldPosition.y + center_.y * worldScale.y,
		worldPosition.z + center_.z * worldScale.z,
	};

	const Vector3 halfSize{
		size_.x * worldScale.x * 0.5f,
		size_.y * worldScale.y * 0.5f,
		size_.z * worldScale.z * 0.5f,
	};

	AABB result{};
	result.min = worldCenter - halfSize;
	result.max = worldCenter + halfSize;

	return result;
}

// ════════════════════════════════════════════════════════════════════
// この2つが当たる組み合わせか
//   片方だけ見ると、設定が食い違ったときの答えが決まらない
//   両方が相手を受け入れたときだけ当たる、というルールにする
// ════════════════════════════════════════════════════════════════════
bool BoxCollider::CanCollideWith(const BoxCollider& other) const {

	return (collisionMask_ & CollisionLayer::ToBit(other.layer_)) != 0
		&& (other.collisionMask_ & CollisionLayer::ToBit(layer_)) != 0;
}

// ════════════════════════════════════════════════════════════════════
// デバッグ線
//   当たり判定は目に見えないので、これが無いと調整できない
// ════════════════════════════════════════════════════════════════════
void BoxCollider::DrawGizmos(PrimitiveDrawer& drawer) const {
	drawer.DrawAABB(GetWorldAABB(), isTrigger_ ? kTriggerColor : kSolidColor);
}
// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void BoxCollider::DrawInspector() {
#ifdef USE_IMGUI

	ImGui::Checkbox("すり抜ける（トリガー）", &isTrigger_);
	ImGui::Checkbox("動かない（壁・床）", &isStatic_);

	ImGui::Separator();

	// ───── レイヤー ─────
	int layer = static_cast<int>(layer_);

	if (ImGui::Combo("レイヤー", &layer,
		CollisionLayer::kNames.data(), static_cast<int>(CollisionLayer::kCount))) {
		layer_ = static_cast<uint32_t>(layer);
	}

	// ───── 当たる相手 ─────
	if (ImGui::TreeNode("当たる相手")) {

		if (ImGui::SmallButton("全部")) {
			collisionMask_ = CollisionLayer::kAll;
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("なし")) {
			collisionMask_ = 0;
		}

		for (uint32_t i = 0; i < CollisionLayer::kCount; ++i) {

			const uint32_t bit = CollisionLayer::ToBit(i);

			//   その桁が立っているか
			bool enabled = (collisionMask_ & bit) != 0;

			if (ImGui::Checkbox(CollisionLayer::kNames[i], &enabled)) {

				if (enabled) {
					collisionMask_ |= bit;    // 桁を立てる
				} else {
					collisionMask_ &= ~bit;   // 桁を落とす
				}
			}
		}

		ImGui::TreePop();
	}

	ImGui::Separator();

	ImGui::DragFloat3("中心のずれ", &center_.x, 0.01f);

	//   0 以下にすると箱が潰れて当たらなくなるので、下限を入れる
	ImGui::DragFloat3("大きさ", &size_.x, 0.01f, 0.01f, 1000.0f);

	//   いまのワールド座標。親子関係があると、設定値だけでは分かりにくい
	const AABB worldBox = GetWorldAABB();

	ImGui::Separator();
	ImGui::TextDisabled("min : %.2f, %.2f, %.2f",
		worldBox.min.x, worldBox.min.y, worldBox.min.z);
	ImGui::TextDisabled("max : %.2f, %.2f, %.2f",
		worldBox.max.x, worldBox.max.y, worldBox.max.z);

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
//   レイヤーは番号ではなく名前で保存する
//     番号で保存すると、CollisionLayer.h の途中に1つ足した瞬間、
//     保存済みのファイルの「壁」が「拾い物」に化ける
// ════════════════════════════════════════════════════════════════════
void BoxCollider::Serialize(Json& out) const {

	JsonUtility::Write(out, "center", center_);
	JsonUtility::Write(out, "size", size_);

	out["isTrigger"] = isTrigger_;
	out["isStatic"] = isStatic_;

	out["layer"] = CollisionLayer::kNames[layer_];

	//   当たる相手も、立っている桁を名前に直して並べる
	Json maskNames = Json::array();

	for (uint32_t i = 0; i < CollisionLayer::kCount; ++i) {
		if ((collisionMask_ & CollisionLayer::ToBit(i)) != 0) {
			maskNames.push_back(CollisionLayer::kNames[i]);
		}
	}

	out["collisionMask"] = maskNames;
}

void BoxCollider::Deserialize(const Json& in) {

	center_ = JsonUtility::Read(in, "center", center_);
	size_ = JsonUtility::Read(in, "size", size_);

	isTrigger_ = in.value("isTrigger", isTrigger_);
	isStatic_ = in.value("isStatic", isStatic_);

	if (in.contains("layer") && in["layer"].is_string()) {
		layer_ = CollisionLayer::FromName(in["layer"].get<std::string>());
	}

	// ────────────────────────────────────────────────────────────────
	// 名前の並びを、もう一度ビットに組み直す
	//   途中で止まっても中途半端にならないよう、別の入れ物で組んでから入れる
	// ────────────────────────────────────────────────────────────────
	if (in.contains("collisionMask") && in["collisionMask"].is_array()) {

		uint32_t mask = 0;

		for (const Json& item : in["collisionMask"]) {

			if (!item.is_string()) {
				continue;
			}

			mask |= CollisionLayer::ToBit(
				CollisionLayer::FromName(item.get<std::string>()));
		}

		collisionMask_ = mask;
	}
}