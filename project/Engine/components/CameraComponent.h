#pragma once

#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// カメラ
//   「どこから、どちらを向いて」は持ち主の Transform が持つ
//   このコンポーネントが持つのは「どう映すか」だけ
//
//   ── ビュー行列とは ──
//     世界をカメラの逆向きに動かして、カメラを原点へ持ってくる行列
//     だから「持ち主のワールド行列の逆行列」で作れる
//
//   ── 射影行列とは ──
//     視錐台の中身を、画面の四角に押し込む行列
//     画角・手前の面・奥の面・画面の縦横比で決まる
//
//   親子付けできるのが利点
//     プレイヤーの子にすれば、それだけで追従カメラになる
// ════════════════════════════════════════════════════════════════════
class CameraComponent : public Component {
public:
	void LateUpdate() override;
	void DrawInspector() override;
	void DrawGizmos(PrimitiveDrawer& drawer) const override;
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "Camera"; }

	// ────────────────────────────────────────────────────────────────
	// 行列（Update が作る）
	// ────────────────────────────────────────────────────────────────
	const Matrix4x4& GetViewMatrix() const { return viewMatrix_; }
	const Matrix4x4& GetProjectionMatrix() const { return projectionMatrix_; }

	/// <summary>ビュー行列 × 射影行列。描画時はこれを渡す</summary>
	const Matrix4x4& GetViewProjectionMatrix() const { return viewProjectionMatrix_; }

	/// <summary>カメラのワールド座標。鏡面反射の視線計算に使う</summary>
	const Vector3& GetWorldPosition() const { return worldPosition_; }

	// ────────────────────────────────────────────────────────────────
	// どう映すか
	// ────────────────────────────────────────────────────────────────
	float GetFovY() const { return fovY_; }
	void SetFovY(float fovY) { fovY_ = fovY; }

	float GetNearClip() const { return nearClip_; }
	void SetNearClip(float nearClip) { nearClip_ = nearClip; }

	float GetFarClip() const { return farClip_; }
	void SetFarClip(float farClip) { farClip_ = farClip; }

private:
	// 縦方向の画角（ラジアン）。約26度
	float fovY_ = 0.45f;

	// これより近い／遠いものは映さない
	float nearClip_ = 0.1f;
	float farClip_ = 100.0f;

	// ────────────────────────────────────────────────────────────────
	// Update が作るもの
	//   画面の縦横比は毎フレーム画面から取るので、持たない
	// ────────────────────────────────────────────────────────────────
	Vector3   worldPosition_{};
	Matrix4x4 viewMatrix_{};
	Matrix4x4 projectionMatrix_{};
	Matrix4x4 viewProjectionMatrix_{};
};