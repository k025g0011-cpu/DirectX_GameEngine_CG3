#include "InputActions.h"

#include <cmath>

#include "Input.h"

namespace {

	// ════════════════════════════════════════════════════════════════
	// キーの調べ方
	//   「押し続け」「押した瞬間」「離した瞬間」で呼ぶ関数が違うだけなので、
	//   種類を引数で渡して、ループは1つにまとめる
	// ════════════════════════════════════════════════════════════════
	enum class KeyPhase {
		Down,        // 押し続けている
		Triggered,   // 押した瞬間
		Released,    // 離した瞬間
	};

	bool CheckKey(const Input& input, uint8_t key, KeyPhase phase) {

		switch (phase) {
		case KeyPhase::Down:      return input.PushKey(key);
		case KeyPhase::Triggered: return input.TriggerKey(key);
		case KeyPhase::Released:  return input.ReleaseTriggerKey(key);
		}

		return false;
	}

	//   どれか1つでも当てはまれば true
	bool CheckAnyKey(const Input& input, const std::vector<uint8_t>& keys, KeyPhase phase) {

		for (uint8_t key : keys) {
			if (CheckKey(input, key, phase)) {
				return true;
			}
		}

		return false;
	}
	// ════════════════════════════════════════════════════════════════
	// パッドのボタンも同じ形で調べる
	//   違うのは「番号」ではなく「桁」で指すことだけ
	// ════════════════════════════════════════════════════════════════
	bool CheckPadButton(const Input& input, uint16_t button, KeyPhase phase) {

		switch (phase) {
		case KeyPhase::Down:      return input.PushPadButton(button);
		case KeyPhase::Triggered: return input.TriggerPadButton(button);
		case KeyPhase::Released:  return input.ReleaseTriggerPadButton(button);
		}

		return false;
	}

	bool CheckAnyPadButton(const Input& input,
		const std::vector<uint16_t>& buttons, KeyPhase phase) {

		for (uint16_t button : buttons) {
			if (CheckPadButton(input, button, phase)) {
				return true;
			}
		}

		return false;
	}

	// ════════════════════════════════════════════════════════════════
	// 1つの割り当てを、キーとパッドの両方で調べる
	//   どちらで押されても同じ扱いにする
	// ════════════════════════════════════════════════════════════════
	bool CheckAction(const Input& input, const InputActions::Action& action, KeyPhase phase) {
		return CheckAnyKey(input, action.keys, phase)
			|| CheckAnyPadButton(input, action.padButtons, phase);
	}

	bool CheckActionNegative(const Input& input, const InputActions::Action& action, KeyPhase phase) {
		return CheckAnyKey(input, action.negativeKeys, phase)
			|| CheckAnyPadButton(input, action.negativePadButtons, phase);
	}

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 既定の割り当て
//   ここを書き換えれば、ゲーム側を触らずに操作が変わる
// ════════════════════════════════════════════════════════════════════
void InputActions::Initialize(const Input* input) {

	input_ = input;

	// ───── 移動（軸として使う） ─────
	AddKey("MoveX", DIK_D);
	AddKey("MoveX", DIK_RIGHT);
	AddNegativeKey("MoveX", DIK_A);
	AddNegativeKey("MoveX", DIK_LEFT);

	AddKey("MoveY", DIK_W);
	AddKey("MoveY", DIK_UP);
	AddNegativeKey("MoveY", DIK_S);
	AddNegativeKey("MoveY", DIK_DOWN);

	// ───── ボタン ─────
	AddKey("Jump", DIK_SPACE);

	AddKey("Attack", DIK_J);
	AddKey("Attack", DIK_LCONTROL);

	AddKey("Submit", DIK_RETURN);
	AddKey("Submit", DIK_SPACE);

	//   ESC はアプリ終了に使われているので、別のキーを割り当てる
	AddKey("Cancel", DIK_BACK);

	AddKey("Pause", DIK_P);


	// ───── ゲームパッド ─────
	//   ここを足すだけで、ゲーム側は1行も変えずにパッドで動くようになる

	//   十字キー
	AddPadButton("MoveX", XINPUT_GAMEPAD_DPAD_RIGHT);
	AddNegativePadButton("MoveX", XINPUT_GAMEPAD_DPAD_LEFT);

	AddPadButton("MoveY", XINPUT_GAMEPAD_DPAD_UP);
	AddNegativePadButton("MoveY", XINPUT_GAMEPAD_DPAD_DOWN);

	//   左スティック
	SetStickAxis("MoveX", StickAxis::LeftX);
	SetStickAxis("MoveY", StickAxis::LeftY);

	//   ボタン
	AddPadButton("Jump", XINPUT_GAMEPAD_A);
	AddPadButton("Attack", XINPUT_GAMEPAD_X);
	AddPadButton("Submit", XINPUT_GAMEPAD_A);
	AddPadButton("Cancel", XINPUT_GAMEPAD_B);
	AddPadButton("Pause", XINPUT_GAMEPAD_START);
}

// ════════════════════════════════════════════════════════════════════
// ボタンとして調べる
// ════════════════════════════════════════════════════════════════════
bool InputActions::IsDown(std::string_view actionName) const {

	const Action* action = Find(actionName);

	//   割り当てが無い名前は「押されていない」。打ち間違えても落ちない
	if (action == nullptr || input_ == nullptr) {
		return false;
	}

	//   キーボードとパッドの両方を見る
	return CheckAction(*input_, *action, KeyPhase::Down);
}

bool InputActions::IsTriggered(std::string_view actionName) const {

	const Action* action = Find(actionName);

	if (action == nullptr || input_ == nullptr) {
		return false;
	}

	return CheckAction(*input_, *action, KeyPhase::Triggered);
}

bool InputActions::IsReleased(std::string_view actionName) const {

	const Action* action = Find(actionName);

	if (action == nullptr || input_ == nullptr) {
		return false;
	}

	return CheckAction(*input_, *action, KeyPhase::Released);
}

// ════════════════════════════════════════════════════════════════════
// 軸として調べる
//   ＋側と−側を独立に見て、その差を返す
//     両方押されていれば 0（打ち消し合う）
// ════════════════════════════════════════════════════════════════════
float InputActions::GetAxis(std::string_view axisName) const {

	const Action* action = Find(axisName);

	if (action == nullptr || input_ == nullptr) {
		return 0.0f;
	}

	//   キーとパッドのボタンは、押したら 1 の「入り切り」
	const float positive =
		CheckAction(*input_, *action, KeyPhase::Down) ? 1.0f : 0.0f;

	const float negative =
		CheckActionNegative(*input_, *action, KeyPhase::Down) ? 1.0f : 0.0f;

	const float digital = positive - negative;

	//   スティックは途中の値も持てる
	const float stick = GetStickValue(action->stickAxis);

	//   倒し具合が大きいほうを採用する
	//     キーを押していなければスティックが、
	//     スティックを倒していなければキーが残る
	return (std::abs(stick) > std::abs(digital)) ? stick : digital;
}

// ════════════════════════════════════════════════════════════════════
// スティックから1本ぶんの値を取り出す
// ════════════════════════════════════════════════════════════════════
float InputActions::GetStickValue(StickAxis axis) const {

	if (input_ == nullptr) {
		return 0.0f;
	}

	switch (axis) {
	case StickAxis::LeftX:  return input_->GetLeftStick().x;
	case StickAxis::LeftY:  return input_->GetLeftStick().y;
	case StickAxis::RightX: return input_->GetRightStick().x;
	case StickAxis::RightY: return input_->GetRightStick().y;
	default:                return 0.0f;
	}
}

// ════════════════════════════════════════════════════════════════════
// 移動入力
// ════════════════════════════════════════════════════════════════════
Vector2 InputActions::GetMoveAxis() const {

	Vector2 move{ GetAxis("MoveX"), GetAxis("MoveY") };

	//   斜めに入れると長さが約 1.41 になり、斜めだけ速くなってしまう
	//     長さが 1 を超えたときだけ、長さ 1 に縮める
	const float length = std::sqrt(move.x * move.x + move.y * move.y);

	if (length > 1.0f) {
		move.x /= length;
		move.y /= length;
	}

	return move;
}

// ════════════════════════════════════════════════════════════════════
// 割り当ての編集
// ════════════════════════════════════════════════════════════════════
void InputActions::AddKey(const std::string& actionName, uint8_t key) {
	FindOrCreate(actionName).keys.push_back(key);
}

void InputActions::AddNegativeKey(const std::string& actionName, uint8_t key) {
	FindOrCreate(actionName).negativeKeys.push_back(key);
}

// ════════════════════════════════════════════════════════════════════
// 名前から探す
//   数が少ないので素直に全部見る
// ════════════════════════════════════════════════════════════════════
const InputActions::Action* InputActions::Find(std::string_view name) const {

	for (const Action& action : actions_) {
		if (action.name == name) {
			return &action;
		}
	}

	return nullptr;
}

InputActions::Action& InputActions::FindOrCreate(const std::string& name) {

	for (Action& action : actions_) {
		if (action.name == name) {
			return action;
		}
	}

	Action created{};
	created.name = name;
	actions_.push_back(created);

	return actions_.back();
}

void InputActions::AddPadButton(const std::string& actionName, uint16_t button) {
	FindOrCreate(actionName).padButtons.push_back(button);
}

void InputActions::AddNegativePadButton(const std::string& actionName, uint16_t button) {
	FindOrCreate(actionName).negativePadButtons.push_back(button);
}

void InputActions::SetStickAxis(const std::string& actionName, StickAxis axis) {
	FindOrCreate(actionName).stickAxis = axis;
}