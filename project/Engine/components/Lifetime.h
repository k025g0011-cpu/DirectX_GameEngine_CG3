#pragma once

#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// 決まった秒数が過ぎたら、持ち主ごと破棄するコンポーネント
//   弾・エフェクト・瓦礫のように「放っておくと消えるもの」に付ける
//   ・残り時間は毎フレーム GetDeltaTime() ぶん減る
//   ・一時停止中は GetDeltaTime() が 0 を返すので、寿命も止まる
//   ・SetEnabled(false) でも止まる（Component 共通の仕組み）
// ════════════════════════════════════════════════════════════════════
class Lifetime : public Component {
public:
	/// <summary>寿命（秒）を指定して作る</summary>
	/// <param name="duration">何秒で消えるか。既定は3秒</param>
	explicit Lifetime(float duration = 3.0f)
		: duration_(duration), remaining_(duration) {}

	// ───── Component の実装 ─────
	void Update() override;
	void DrawInspector() override;
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "Lifetime"; }

	// ───── 自分固有の機能 ─────
	float GetRemaining() const { return remaining_; }

	/// <summary>寿命を設定し直して、最初から数え直す</summary>
	///   弾を使い回す（プール）ようになったときに使う
	void Restart(float duration) {
		duration_ = duration;
		remaining_ = duration;
	}

private:
	// 設定した寿命。表示と数え直しに使う
	float duration_ = 3.0f;

	// 残り時間。0 以下になったら持ち主を破棄する
	float remaining_ = 3.0f;
};