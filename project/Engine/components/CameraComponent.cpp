#include "CameraComponent.h"

#include <array>
#include <cmath>

#include "EngineContext.h"
#include "GameObject.h"
#include "PrimitiveDrawer.h"
#include "WinApp.h"

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace {

	// 視錐台のギズモの色
	constexpr Vector4 kFrustumColor{ 0.95f, 0.9f, 0.4f, 1.0f };

	// ════════════════════════════════════════════════════════════════
	// 軸の長さを 1 に揃えた行列を返す
	//   カメラのオブジェクトを拡大していると、見え方が歪んでしまう
	//   位置と向きだけを取り出すために、長さを戻す
	// ════════════════════════════════════════════════════════════════
	Matrix4x4 NormalizeAxes(const Matrix4x4& matrix) {

		Matrix4x4 result = matrix;

		//   0〜2 行目が X/Y/Z 軸の向き。3行目は位置なので触らない
		for (int row = 0; row < 3; ++row) {

			const Vector3 axis{ result.m[row][0], result.m[row][1], result.m[row][2] };
			const float length = Length(axis);

			//   長さ 0 の軸は割れない
			if (length <= 0.0f) {
				continue;
			}

			result.m[row][0] /= length;
			result.m[row][1] /= length;
			result.m[row][2] /= length;
		}

		return result;
	}

	// ════════════════════════════════════════════════════════════════
	// いまの画面の縦横比
	// ════════════════════════════════════════════════════════════════
	float GetScreenAspectRatio(const EngineContext& context) {

		const WinApp* winApp = context.winApp;

		return static_cast<float>(winApp->GetClientWidth())
			/ static_cast<float>(winApp->GetClientHeight());
	}

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 行列を作り直す
// ════════════════════════════════════════════════════════════════════
void CameraComponent::LateUpdate() {

	// ────────────────────────────────────────────────────────────────
	// ① 持ち主のワールド行列から、位置と向きを取り出す
	//    親がいれば、親の動きもすでに含まれている
	// ────────────────────────────────────────────────────────────────
	const Matrix4x4 world = NormalizeAxes(GetOwner()->GetWorldMatrix());

	worldPosition_ = { world.m[3][0], world.m[3][1], world.m[3][2] };

	// ────────────────────────────────────────────────────────────────
	// ② ビュー行列 ＝ ワールド行列の逆行列
	//    「カメラを動かす」のではなく「世界をカメラの逆向きに動かす」
	// ────────────────────────────────────────────────────────────────
	viewMatrix_ = Inverse(world);

	// ────────────────────────────────────────────────────────────────
	// ③ 射影行列
	//    縦横比は画面が変われば変わるので、毎フレーム取り直す
	// ────────────────────────────────────────────────────────────────
	projectionMatrix_ = MakePerspectiveMatrix(
		fovY_, GetScreenAspectRatio(GetContext()), nearClip_, farClip_);

	// ────────────────────────────────────────────────────────────────
	// ④ 合成しておく
	//    描くオブジェクトの数だけ掛け算するのは無駄
	// ────────────────────────────────────────────────────────────────
	viewProjectionMatrix_ = viewMatrix_ * projectionMatrix_;
}

// ════════════════════════════════════════════════════════════════════
// 視錐台を線で描く
//   どこを映しているかが、編集ビューで目に見えるようにする
// ════════════════════════════════════════════════════════════════════
void CameraComponent::DrawGizmos(PrimitiveDrawer& drawer) const {

	const Matrix4x4 world = NormalizeAxes(GetOwner()->GetWorldMatrix());
	const float aspectRatio = GetScreenAspectRatio(GetContext());

	//   距離 1 のところでの、画面の高さの半分
	const float tangent = std::tan(fovY_ * 0.5f);

	//   4隅の符号。左上 → 右上 → 右下 → 左下 の順に回る
	constexpr std::array<Vector2, 4> kCornerSigns{ {
		{ -1.0f,  1.0f },{ 1.0f,  1.0f },{ 1.0f, -1.0f },{ -1.0f, -1.0f },
	} };

	std::array<Vector3, 4> nearCorners{};
	std::array<Vector3, 4> farCorners{};

	const float nearHalfHeight = tangent * nearClip_;
	const float farHalfHeight = tangent * farClip_;

	for (size_t i = 0; i < kCornerSigns.size(); ++i) {

		//   カメラから見た位置を作ってから、ワールドへ運ぶ
		nearCorners[i] = TransformPoint({
			kCornerSigns[i].x * nearHalfHeight * aspectRatio,
			kCornerSigns[i].y * nearHalfHeight,
			nearClip_ }, world);

		farCorners[i] = TransformPoint({
			kCornerSigns[i].x * farHalfHeight * aspectRatio,
			kCornerSigns[i].y * farHalfHeight,
			farClip_ }, world);
	}

	//   手前の四角・奥の四角・それをつなぐ4本
	for (size_t i = 0; i < 4; ++i) {

		const size_t next = (i + 1) % 4;

		drawer.DrawLine3d(nearCorners[i], nearCorners[next], kFrustumColor);
		drawer.DrawLine3d(farCorners[i], farCorners[next], kFrustumColor);
		drawer.DrawLine3d(nearCorners[i], farCorners[i], kFrustumColor);
	}
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void CameraComponent::DrawInspector() {
#ifdef USE_IMGUI

	//   画角はラジアンより度のほうが分かりやすいので、表示だけ変換する
	float fovDegrees = fovY_ * 180.0f / kPi;

	if (ImGui::DragFloat("画角（縦）", &fovDegrees, 0.5f, 1.0f, 179.0f, "%.1f 度")) {
		fovY_ = fovDegrees * kPi / 180.0f;
	}

	ImGui::DragFloat("手前の面", &nearClip_, 0.01f, 0.01f, 100.0f, "%.2f");
	ImGui::DragFloat("奥の面", &farClip_, 1.0f, 1.0f, 10000.0f, "%.0f");

	//   手前が奥を追い越すと、何も映らなくなる
	if (nearClip_ >= farClip_) {
		nearClip_ = farClip_ - 0.01f;
	}

	ImGui::Separator();
	ImGui::TextDisabled("位置と向きは Transform が持つ");
	ImGui::TextDisabled("ワールド位置 : %.2f, %.2f, %.2f",
		worldPosition_.x, worldPosition_.y, worldPosition_.z);

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
//   行列は書かない。Transform と画角から毎フレーム作り直されるため
// ════════════════════════════════════════════════════════════════════
void CameraComponent::Serialize(Json& out) const {

	out["fovY"] = fovY_;
	out["nearClip"] = nearClip_;
	out["farClip"] = farClip_;
}

void CameraComponent::Deserialize(const Json& in) {

	fovY_ = in.value("fovY", fovY_);
	nearClip_ = in.value("nearClip", nearClip_);
	farClip_ = in.value("farClip", farClip_);
}