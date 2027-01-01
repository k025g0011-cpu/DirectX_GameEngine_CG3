#pragma once

#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// 重力で落ちる体
//   速度を持ち、毎フレーム重力を足して、その速度で位置を動かす
//
//   壁や床で止まるのは、当たり判定の押し戻しがやっている
//   ここが持つのは「落ちること」と「床に乗っているかの判定」だけ
//
//   ── 接地の判定 ──
//     当たった相手の上面が、自分の下端とほぼ同じ高さなら、その上に乗っている
//     当たり判定は更新のあとに走るので、使うのは1フレーム前の結果になる
//
//   BoxCollider が付いていないと、接地は一生 false のまま
// ════════════════════════════════════════════════════════════════════
class GravityBody : public Component {
public:
	void Update() override;
	void OnCollisionStay(GameObject& other) override;
	void DrawInspector() override;
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "GravityBody"; }

	/// <summary>床の上に乗っているか</summary>
	bool IsGrounded() const { return isGrounded_; }

	/// <summary>最後に接地していてからの経過秒数。接地中は 0</summary>
	///   「崖を離れた直後ならジャンプを許す」といった猶予に使う
	///   bool を直接見るより、コンポーネントの更新順に左右されにくい
	float GetTimeSinceGrounded() const { return timeSinceGrounded_; }

	const Vector3& GetVelocity() const { return velocity_; }
	void SetVelocity(const Vector3& velocity) { velocity_ = velocity; }

	/// <summary>上向きに跳ばす。ジャンプに使う</summary>
	/// <param name="speed">初速（1秒あたり）</param>
	void Jump(float speed);

private:
	// 1秒あたりに、下向きの速度がどれだけ増えるか
	float gravity_ = 20.0f;

	// 落ちる速さの上限
	//   これが無いと、長く落ちるほど1フレームの移動量が増え、床を通り抜ける
	float maxFallSpeed_ = 30.0f;

	// いまの速度（ワールド。単位は「1秒あたり」）
	Vector3 velocity_{ 0.0f, 0.0f, 0.0f };

	// 床の上に乗っているか。毎フレーム、当たり判定が決め直す
	bool isGrounded_ = false;

	// 最後に接地していてからの経過秒数
	//   接地中は 0。浮いている間は増え続ける
	float timeSinceGrounded_ = 0.0f;
};