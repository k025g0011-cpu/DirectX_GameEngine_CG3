#include "PlayerMover.h"

#include <cmath>

#include "EngineContext.h"
#include "GameObject.h"
#include "GameTime.h"
#include "InputActions.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace {

	// これより小さい入力は「倒していない」とみなす
	//   小数の比較に == を使わないための下限
	constexpr float kInputThreshold = 0.01f;

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 毎フレームの移動
// ════════════════════════════════════════════════════════════════════
void PlayerMover::Update() {

	const EngineContext& context = GetContext();

	//   -1〜1 の2次元
	//     どの機器で入力されたかは、ここでは分からないし、知る必要もない
	const Vector2 input = context.inputActions->GetMoveAxis();

	const float inputLength = std::sqrt(input.x * input.x + input.y * input.y);

	if (inputLength < kInputThreshold) {
		return;
	}

	//   走るかどうか
	const float speed =
		context.inputActions->IsDown("Attack") ? dashSpeed_ : walkSpeed_;

	//   1秒あたりの速さ × 経過時間 ＝ このフレームで進む距離
	const float distance = speed * context.gameTime->GetDeltaTime();

	Transform& transform = GetOwner()->GetTransform();

	//   入力の上下（y）を、ワールドの奥行き（Z）に写す
	transform.translate += Vector3{ input.x * distance, 0.0f, input.y * distance };

	//   進む向きへ体を回す
	if (faceMoveDirection_) {

		//   +Z を 0 度としたときの角度
		//     Y 軸まわりに θ 回すと、向きは (sinθ, 0, cosθ) になる
		//     よって θ = atan2(x, z)
		const float yaw = std::atan2(input.x, input.y);

		transform.rotate = MakeRotateAxisAngleQuaternion({ 0.0f, 1.0f, 0.0f }, yaw);
	}
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void PlayerMover::DrawInspector() {
#ifdef USE_IMGUI

	ImGui::DragFloat("歩く速さ", &walkSpeed_, 0.1f, 0.0f, 100.0f, "%.1f /秒");
	ImGui::DragFloat("走る速さ", &dashSpeed_, 0.1f, 0.0f, 100.0f, "%.1f /秒");
	ImGui::Checkbox("進む向きを向く", &faceMoveDirection_);

	ImGui::Separator();
	ImGui::TextDisabled("WASD / 矢印 / 十字 / 左スティック で移動");
	ImGui::TextDisabled("Attack（J / Ctrl / X）を押している間、走る");

	//   いまの入力。動かないときの切り分けに使う
	const Vector2 input = GetContext().inputActions->GetMoveAxis();
	ImGui::TextDisabled("いまの入力 : %+.2f, %+.2f", input.x, input.y);

#endif
}