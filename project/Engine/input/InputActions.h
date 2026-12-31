#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "MathUtility.h"   // Vector2

// 前方宣言（ポインタでしか持たない）
class Input;

// ════════════════════════════════════════════════════════════════════
// 軸に使うスティック
//   どのスティックのどちら向きを読むか
// ════════════════════════════════════════════════════════════════════
enum class StickAxis {
	None,     // スティックは使わない（キーとボタンだけ）
	LeftX,
	LeftY,
	RightX,
	RightY,
};

// ════════════════════════════════════════════════════════════════════
// 入力の割り当て
//   「Jump」のような名前と、実際のキーを結びつける表
//
//   なぜ間に名前を挟むのか
//     ゲーム側が DIK_SPACE と直接書いていると、
//     キーを変えたいときにゲーム側を全部書き換えることになる
//     名前で書いておけば、直すのはこの表だけで済む
//     ゲームパッドを足すときも、ゲーム側は1行も変わらない
//
//   1つの名前に複数のキーを割り当てられる
//     どれか1つ押されていれば「押している」とみなす（D と → の両方、など）
//
//   軸（-1〜1）も同じ仕組み
//     ＋側のキーと−側のキーを両方持たせ、その差を返すだけ
// ════════════════════════════════════════════════════════════════════
class InputActions {
public:
	// ────────────────────────────────────────────────────────────────
	// 割り当て1つぶん
	//   引数や戻り値に使う関数より「上」に書く必要がある
	// ────────────────────────────────────────────────────────────────
	struct Action {
		std::string name;

		//   キーボード（番号で指す）
		std::vector<uint8_t> keys;           // ＋側
		std::vector<uint8_t> negativeKeys;   // −側

		//   ゲームパッドのボタン（桁で指す）
		std::vector<uint16_t> padButtons;           // ＋側
		std::vector<uint16_t> negativePadButtons;   // −側

		//   軸として使うスティック。None なら使わない
		StickAxis stickAxis = StickAxis::None;
	};

	/// <summary>既定の割り当てを作る</summary>
	void Initialize(const Input* input);

	// ───── ボタンとして使う ─────

	/// <summary>押し続けている</summary>
	bool IsDown(std::string_view actionName) const;

	/// <summary>押した瞬間</summary>
	bool IsTriggered(std::string_view actionName) const;

	/// <summary>離した瞬間</summary>
	bool IsReleased(std::string_view actionName) const;

	// ───── 軸として使う ─────

	/// <summary>-1〜1。＋側と−側の差</summary>
	float GetAxis(std::string_view axisName) const;

	/// <summary>移動入力（MoveX と MoveY）</summary>
	///   斜めでも長さが 1 を超えない。斜めだけ速くなるのを防ぐ
	Vector2 GetMoveAxis() const;

	// ───── 割り当ての編集 ─────

	/// <summary>名前に＋側のキーを足す。無い名前なら新しく作る</summary>
	void AddKey(const std::string& actionName, uint8_t key);

	/// <summary>名前に−側のキーを足す（軸用）</summary>
	void AddNegativeKey(const std::string& actionName, uint8_t key);

	/// <summary>名前に＋側のパッドボタンを足す</summary>
	void AddPadButton(const std::string& actionName, uint16_t button);

	/// <summary>名前に−側のパッドボタンを足す（軸用）</summary>
	void AddNegativePadButton(const std::string& actionName, uint16_t button);

	/// <summary>この名前をスティックにも反応させる</summary>
	void SetStickAxis(const std::string& actionName, StickAxis axis);

	/// <summary>割り当てを全部消す</summary>
	void Clear() { actions_.clear(); }

	/// <summary>一覧（設定画面やデバッグ表示用）</summary>
	std::span<const Action> GetActions() const { return actions_; }

private:
	/// <summary>名前から探す。無ければ nullptr</summary>
	const Action* Find(std::string_view name) const;

	/// <summary>名前から探す。無ければ作る</summary>
	Action& FindOrCreate(const std::string& name);

	/// <summary>スティックから1本ぶんの値を取り出す</summary>
	float GetStickValue(StickAxis axis) const;

	// 借りているもの（所有していない）
	const Input* input_ = nullptr;

	//   数が少ないので素直に並べて線形に探す
	//     順番が保たれるので、設定画面にそのまま並べられる
	std::vector<Action> actions_;
};