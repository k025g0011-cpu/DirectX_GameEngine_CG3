#include "CameraFollow.h"

#include <cmath>

#include "EngineContext.h"
#include "GameObject.h"
#include "GameTime.h"
#include "JsonUtility.h"
#include "Scene.h"

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// 毎フレーム、相手を追いかける
//   LateUpdate なのは、相手が動き終わって、めり込みも直ったあとの
//   位置を読む必要があるため
//     Update に置くと、押し戻される前の位置を拾ってカメラが揺れる
// ════════════════════════════════════════════════════════════════════
void CameraFollow::LateUpdate() {

	//   相手は毎フレーム引き直す。消えていれば nullptr が返る
	Scene* scene = GetOwner()->GetScene();

	if (scene == nullptr) {
		return;
	}

	const GameObject* target = scene->FindById(targetId_);

	if (target == nullptr) {
		return;
	}

	// ────────────────────────────────────────────────────────────────
	// ① 本来いるべき位置
	// ────────────────────────────────────────────────────────────────
	const Matrix4x4 targetWorld = target->GetWorldMatrix();

	const Vector3 targetPosition{
		targetWorld.m[3][0], targetWorld.m[3][1], targetWorld.m[3][2] };

	const Vector3 desiredPosition = targetPosition + offset_;

	// ────────────────────────────────────────────────────────────────
	// ② そこへ少しずつ近づく
	//    残っている差の一部だけを詰める
	//    exp を使うと、フレームレートが変わっても同じ動きになる
	// ────────────────────────────────────────────────────────────────
	Transform& transform = GetOwner()->GetTransform();

	const float deltaTime = GetContext().gameTime->GetDeltaTime();

	//   0 以下なら補間しない（瞬間移動）
	//   予約が入っているときも、今回だけ一気に詰める
	const float t = (snapRequested_ || smoothness_ <= 0.0f)
		? 1.0f
		: 1.0f - std::exp(-smoothness_ * deltaTime);

	//   1回使ったら戻す
	snapRequested_ = false;

	transform.translate += (desiredPosition - transform.translate) * t;

	// ────────────────────────────────────────────────────────────────
	// ③ 相手のほうを向く
	// ────────────────────────────────────────────────────────────────
	if (!lookAtTarget_) {
		return;
	}

	const Vector3 toTarget = targetPosition - transform.translate;

	//   真上・真下から見下ろしていると、横向きが決まらない
	const float horizontal = std::sqrt(toTarget.x * toTarget.x + toTarget.z * toTarget.z);

	if (horizontal < 0.0001f) {
		return;
	}

	//   左右の首振り。+Z を 0 度としたときの角度
	const float yaw = std::atan2(toTarget.x, toTarget.z);

	//   上下の見上げ・見下ろし。下を向くほど正の値になる
	const float pitch = std::atan2(-toTarget.y, horizontal);

	//   左に掛けたほうが先に適用される
	//     ピッチはカメラのローカル X 軸、ヨーはワールド Y 軸まわり
	transform.rotate =
		MakeRotateAxisAngleQuaternion({ 1.0f, 0.0f, 0.0f }, pitch)
		* MakeRotateAxisAngleQuaternion({ 0.0f, 1.0f, 0.0f }, yaw);
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void CameraFollow::DrawInspector() {
#ifdef USE_IMGUI

	Scene* scene = GetOwner()->GetScene();

	if (scene == nullptr) {
		return;
	}

	// ───── 追う相手を一覧から選ぶ ─────
	const GameObject* target = scene->FindById(targetId_);

	const char* preview = (target != nullptr) ? target->GetName().c_str() : "(なし)";

	if (ImGui::BeginCombo("追う相手", preview)) {

		if (ImGui::Selectable("(なし)", targetId_ == 0)) {
			targetId_ = 0;
		}

		for (const std::unique_ptr<GameObject>& object : scene->GetGameObjects()) {

			//   自分を追っても動かないので、一覧から外す
			if (object.get() == GetOwner()) {
				continue;
			}

			//   同じ名前のオブジェクトがあっても区別できるよう、ID で分ける
			ImGui::PushID(static_cast<int>(object->GetId()));

			if (ImGui::Selectable(object->GetName().c_str(),
				object->GetId() == targetId_)) {
				targetId_ = object->GetId();
			}

			ImGui::PopID();
		}

		ImGui::EndCombo();
	}

	ImGui::DragFloat3("相手からのずれ", &offset_.x, 0.1f);
	ImGui::DragFloat("追いつく速さ", &smoothness_, 0.1f, 0.0f, 50.0f, "%.1f");
	ImGui::Checkbox("相手のほうを向く", &lookAtTarget_);

	if (smoothness_ <= 0.0f) {
		ImGui::TextDisabled("0 なら瞬間移動（補間しない）");
	}

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
//   snapRequested_ は書かない。1フレームだけの予約なので
//
//   targetId_ には、この先で直さないといけない問題がある（後述）
// ════════════════════════════════════════════════════════════════════
void CameraFollow::Serialize(Json& out) const {

	out["targetId"] = targetId_;

	JsonUtility::Write(out, "offset", offset_);

	out["smoothness"] = smoothness_;
	out["lookAtTarget"] = lookAtTarget_;
}

void CameraFollow::Deserialize(const Json& in) {

	targetId_ = in.value("targetId", targetId_);

	offset_ = JsonUtility::Read(in, "offset", offset_);

	smoothness_ = in.value("smoothness", smoothness_);
	lookAtTarget_ = in.value("lookAtTarget", lookAtTarget_);
}