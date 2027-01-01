#include "GravityBody.h"

#include "BoxCollider.h"
#include "EngineContext.h"
#include "GameObject.h"
#include "GameTime.h"

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace {

	// 接地とみなす、高さのずれの許容
	//   押し戻しがわざと残す重なり（0.01）より、少し大きくしておく
	constexpr float kGroundThreshold = 0.05f;

	// 接地中に、床へ押し付け続ける速さ
	//   0 にすると、わずかな段差で接触が切れて「落ちている」判定になる
	constexpr float kStickToGroundSpeed = 0.5f;

	// 「猶予は使い切った」とみなす、十分に大きな秒数
	//   跳んだ直後に、猶予でもう一度跳べてしまうのを防ぐ
	constexpr float kAirborneMark = 1000.0f;

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 毎フレームの落下
// ════════════════════════════════════════════════════════════════════
void GravityBody::Update() {

	const float deltaTime = GetContext().gameTime->GetDeltaTime();

	if (isGrounded_) {

		//   接地している間は 0 のまま
		timeSinceGrounded_ = 0.0f;

		//   床へ軽く押し付けて、接触を保つ
		//     0 にすると、段差や坂で1フレームだけ離れ、落下が始まってしまう
		velocity_.y = -kStickToGroundSpeed;

	} else {

		//   浮いている間は増え続ける
		timeSinceGrounded_ += deltaTime;

		//   1秒あたり gravity_ だけ下向きに速くなる
		velocity_.y -= gravity_ * deltaTime;

		//   速くなりすぎると、1フレームで床を飛び越してしまう
		if (velocity_.y < -maxFallSpeed_) {
			velocity_.y = -maxFallSpeed_;
		}
	}

	//   速度で位置を動かす
	//     横の移動は PlayerMover が足すので、ここでは上下だけが効く
	GetOwner()->GetTransform().translate += velocity_ * deltaTime;

	//   このフレームの当たり判定で決め直すので、いったん false へ戻す
	//     床に乗っていれば、このあとの OnCollisionStay が true にする
	isGrounded_ = false;
}

// ════════════════════════════════════════════════════════════════════
// 当たっている相手が床かどうか調べる
// ════════════════════════════════════════════════════════════════════
void GravityBody::OnCollisionStay(GameObject& other) {

	//   もう床を見つけていれば、調べ直さない
	if (isGrounded_) {
		return;
	}

	BoxCollider* myCollider = GetOwner()->GetComponent<BoxCollider>();
	BoxCollider* otherCollider = other.GetComponent<BoxCollider>();

	if (myCollider == nullptr || otherCollider == nullptr) {
		return;
	}

	//   すり抜ける相手の上には乗れない
	if (myCollider->IsTrigger() || otherCollider->IsTrigger()) {
		return;
	}

	const AABB myBox = myCollider->GetWorldAABB();
	const AABB otherBox = otherCollider->GetWorldAABB();

	// ────────────────────────────────────────────────────────────────
	// 相手の上面が、自分の下端とほぼ同じ高さか
	//   横に重なっていることは、ここに来た時点で保証されている
	//   壁なら、相手の上面はもっと高い位置にあるので当てはまらない
	// ────────────────────────────────────────────────────────────────
	if (otherBox.max.y <= myBox.min.y + kGroundThreshold) {
		isGrounded_ = true;

		//   落下を止める。ためた速度を持ち越すと、着地の次に跳ねる
		velocity_.y = 0.0f;
	}
}

// ════════════════════════════════════════════════════════════════════
// 上向きに跳ばす
// ════════════════════════════════════════════════════════════════════
void GravityBody::Jump(float speed) {

	velocity_.y = speed;

	//   跳んだ瞬間から「浮いている」にしないと、
	//   同じフレームの押し付けで速度が打ち消される
	isGrounded_ = false;

	//   猶予を使い切ったことにする
	//     これが無いと、コヨーテタイムの間にもう一度跳べてしまう
	timeSinceGrounded_ = kAirborneMark;
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void GravityBody::DrawInspector() {
#ifdef USE_IMGUI

	ImGui::DragFloat("重力", &gravity_, 0.1f, 0.0f, 200.0f, "%.1f");
	ImGui::DragFloat("落下の上限", &maxFallSpeed_, 0.5f, 1.0f, 200.0f, "%.1f /秒");

	ImGui::Separator();

	ImGui::TextDisabled("接地 : %s（離れて %.2f 秒）",
		isGrounded_ ? "YES" : "no", timeSinceGrounded_);
	ImGui::TextDisabled("速度 : %.2f, %.2f, %.2f",
		velocity_.x, velocity_.y, velocity_.z);

	if (GetOwner()->GetComponent<BoxCollider>() == nullptr) {
		ImGui::TextDisabled("BoxCollider が無いので、床に乗れません");
	}

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
//   設定は2つだけ。残り3つは全部「いまの状態」なので書かない
//     velocity_           … そのときの落ちる速さ
//     isGrounded_         … そのとき床にいたか
//     timeSinceGrounded_  … そのとき離れてから何秒か
//   保存すると、読み込んだ瞬間に落下中のまま始まることになる
// ════════════════════════════════════════════════════════════════════
void GravityBody::Serialize(Json& out) const {

	out["gravity"] = gravity_;
	out["maxFallSpeed"] = maxFallSpeed_;
}

void GravityBody::Deserialize(const Json& in) {

	gravity_ = in.value("gravity", gravity_);
	maxFallSpeed_ = in.value("maxFallSpeed", maxFallSpeed_);
}