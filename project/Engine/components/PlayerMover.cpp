#include "PlayerMover.h"

#include <cmath>

#include "EngineContext.h"
#include "GameObject.h"
#include "GameTime.h"
#include "GravityBody.h"
#include "InputActions.h"
#include "Scene.h"

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "EditorField.h"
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

	//   ジャンプは、横の入力が無くても効かせたいので先に済ませる
	//     下の早期 return に引っかかると、止まったまま跳べなくなる
	UpdateJump();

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
// ジャンプ
//   「押した記憶」と「まだ跳べる猶予」の両方がそろったときに跳ぶ
// ════════════════════════════════════════════════════════════════════
void PlayerMover::UpdateJump() {

	GravityBody* body = GetOwner()->GetComponent<GravityBody>();

	//   重力が無ければ、ジャンプもできない
	if (body == nullptr) {
		return;
	}

	const EngineContext& context = GetContext();
	const float deltaTime = context.gameTime->GetDeltaTime();

	// ────────────────────────────────────────────────────────────────
	// ① 押したことを、しばらく覚えておく
	//    着地より前に押しても取りこぼさない
	// ────────────────────────────────────────────────────────────────
	if (context.inputActions->IsTriggered("Jump")) {
		jumpBufferTimer_ = jumpBufferTime_;
	} else {
		jumpBufferTimer_ -= deltaTime;
	}

	// ────────────────────────────────────────────────────────────────
	// ② 「押した記憶がある」かつ「まだ跳べる」なら跳ぶ
	//    崖を離れた直後も、少しの間は跳べる
	// ────────────────────────────────────────────────────────────────
	if (jumpBufferTimer_ > 0.0f && body->GetTimeSinceGrounded() <= coyoteTime_) {

		body->Jump(jumpSpeed_);

		//   跳んだことを知らせる。誰が聞いているかは知らない
		if (Scene* scene = GetOwner()->GetScene()) {

			GameEvent event{};
			event.name = jumpEventName_;
			event.sender = GetOwner();

			scene->GetEvents().Send(event);
		}

		//   同じ入力で二重に跳ばないよう、記憶を消す
		jumpBufferTimer_ = 0.0f;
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

	ImGui::DragFloat("ジャンプの速さ", &jumpSpeed_, 0.1f, 0.0f, 50.0f, "%.1f");
	ImGui::DragFloat("崖の猶予", &coyoteTime_, 0.01f, 0.0f, 1.0f, "%.2f 秒");
	ImGui::DragFloat("先行入力の猶予", &jumpBufferTime_, 0.01f, 0.0f, 1.0f, "%.2f 秒");

	EditorField::InputText("跳んだときのイベント名", jumpEventName_);

	if (GetOwner()->GetComponent<GravityBody>() == nullptr) {
		ImGui::TextDisabled("GravityBody が無いので、ジャンプできません");
	}

	ImGui::Separator();
	ImGui::TextDisabled("WASD / 矢印 / 十字 / 左スティック で移動");
	ImGui::TextDisabled("Attack（J / Ctrl / X）を押している間、走る");
	ImGui::TextDisabled("Jump（Space / A）でジャンプ");

	//   いまの入力。動かないときの切り分けに使う
	const Vector2 input = GetContext().inputActions->GetMoveAxis();
	ImGui::TextDisabled("いまの入力 : %+.2f, %+.2f", input.x, input.y);

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
//   jumpBufferTimer_ は書かない。押した記憶の残り時間なので
// ════════════════════════════════════════════════════════════════════
void PlayerMover::Serialize(Json& out) const {

	out["walkSpeed"] = walkSpeed_;
	out["dashSpeed"] = dashSpeed_;
	out["faceMoveDirection"] = faceMoveDirection_;

	out["jumpSpeed"] = jumpSpeed_;
	out["coyoteTime"] = coyoteTime_;
	out["jumpBufferTime"] = jumpBufferTime_;
	out["jumpEventName"] = jumpEventName_;
}

void PlayerMover::Deserialize(const Json& in) {

	walkSpeed_ = in.value("walkSpeed", walkSpeed_);
	dashSpeed_ = in.value("dashSpeed", dashSpeed_);
	faceMoveDirection_ = in.value("faceMoveDirection", faceMoveDirection_);

	jumpSpeed_ = in.value("jumpSpeed", jumpSpeed_);
	coyoteTime_ = in.value("coyoteTime", coyoteTime_);
	jumpBufferTime_ = in.value("jumpBufferTime", jumpBufferTime_);
	jumpEventName_ = in.value("jumpEventName", jumpEventName_);
}