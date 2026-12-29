#include "BoxCollider.h"

#include "GameObject.h"
#include "PrimitiveDrawer.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace {

	// ギズモの色（緑）。パーティクルの効果範囲（水色）と区別する
	constexpr Vector4 kColliderColor{ 0.2f, 1.0f, 0.4f, 1.0f };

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
// デバッグ線
//   当たり判定は目に見えないので、これが無いと調整できない
// ════════════════════════════════════════════════════════════════════
void BoxCollider::DrawGizmos(PrimitiveDrawer& drawer) const {
	drawer.DrawAABB(GetWorldAABB(), kColliderColor);
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void BoxCollider::DrawInspector() {
#ifdef USE_IMGUI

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