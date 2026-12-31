#include "InputActions.h"

#include <array>
#include <cmath>
#include <string>
#include <filesystem>
#include <fstream>

#include "Input.h"
#include "Logger.h"   // ConvertString

//   ヘッダ1つだけのライブラリ
//     重いので、.h には絶対に書かない（読み込んだ全ファイルが遅くなる）
#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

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

	// ════════════════════════════════════════════════════════════════
	// キーの表示名
	//   DIK の値は、キーボードが送ってくる番号（スキャンコード）そのもの
	//   Windows に訊けば、配列に合った名前を返してくれる
	//     自分で256個の対応表を書かずに済む
	// ════════════════════════════════════════════════════════════════
	std::string MakeKeyName(uint8_t dik) {

		//   いちばん上のビットは「拡張キー」の印（矢印、テンキーの Enter など）
		const bool isExtended = (dik & 0x80) != 0;

		//   GetKeyNameTextW が求める形に組み直す
		//     16〜23 ビット目にスキャンコード、24 ビット目に拡張の印
		LONG lParam = static_cast<LONG>(dik & 0x7F) << 16;

		if (isExtended) {
			lParam |= 1 << 24;
		}

		std::array<wchar_t, 64> buffer{};

		if (GetKeyNameTextW(lParam, buffer.data(), static_cast<int>(buffer.size())) == 0) {
			//   名前が無いキー。番号をそのまま出す
			return "(" + std::to_string(dik) + ")";
		}

		return ConvertString(buffer.data());
	}

	// ════════════════════════════════════════════════════════════════
	// パッドのボタンの表示名
	//   こちらは16個しか無いので、素直に表にする
	//   待ち受け中に「どのボタンが押されたか」を調べるのにも使う
	// ════════════════════════════════════════════════════════════════
	struct PadButtonName {
		uint16_t    button;
		const char* name;
	};

	constexpr std::array<PadButtonName, 14> kPadButtonNames{ {
		{ XINPUT_GAMEPAD_A,              "A" },
		{ XINPUT_GAMEPAD_B,              "B" },
		{ XINPUT_GAMEPAD_X,              "X" },
		{ XINPUT_GAMEPAD_Y,              "Y" },
		{ XINPUT_GAMEPAD_LEFT_SHOULDER,  "LB" },
		{ XINPUT_GAMEPAD_RIGHT_SHOULDER, "RB" },
		{ XINPUT_GAMEPAD_START,          "START" },
		{ XINPUT_GAMEPAD_BACK,           "BACK" },
		{ XINPUT_GAMEPAD_DPAD_UP,        "十字 上" },
		{ XINPUT_GAMEPAD_DPAD_DOWN,      "十字 下" },
		{ XINPUT_GAMEPAD_DPAD_LEFT,      "十字 左" },
		{ XINPUT_GAMEPAD_DPAD_RIGHT,     "十字 右" },
		{ XINPUT_GAMEPAD_LEFT_THUMB,     "L3" },
		{ XINPUT_GAMEPAD_RIGHT_THUMB,    "R3" },
	} };

	std::string MakePadButtonName(uint16_t button) {

		for (const PadButtonName& entry : kPadButtonNames) {
			if (entry.button == button) {
				return entry.name;
			}
		}

		return "(?)";
	}

	const char* MakeStickAxisName(StickAxis axis) {

		switch (axis) {
		case StickAxis::LeftX:  return "左スティック X";
		case StickAxis::LeftY:  return "左スティック Y";
		case StickAxis::RightX: return "右スティック X";
		case StickAxis::RightY: return "右スティック Y";
		default:                return "なし";
		}
	}

	// 設定ファイルの場所
	//   実行ファイルから見た相対パス
	constexpr const char* kSettingsFilePath = "ProjectSettings/input.json";

	// ファイルの形式の版
	//   あとで形を変えたとき、古いファイルを見分けるために入れておく
	constexpr int kSettingsVersion = 1;

	//   長い名前を短く呼べるようにする
	using Json = nlohmann::json;

	// ════════════════════════════════════════════════════════════════
	// スティックの指定を、文字列と行き来させる
	//
	//   なぜ数値で保存しないのか
	//     enum の途中に値を足すと、以降の番号が全部ずれる
	//     保存済みのファイルの意味が変わってしまう
	//     文字列なら、順番を変えてもずれない
	// ════════════════════════════════════════════════════════════════
	const char* ToStickAxisKey(StickAxis axis) {

		switch (axis) {
		case StickAxis::LeftX:  return "LeftX";
		case StickAxis::LeftY:  return "LeftY";
		case StickAxis::RightX: return "RightX";
		case StickAxis::RightY: return "RightY";
		default:                return "None";
		}
	}

	StickAxis ToStickAxis(const std::string& key) {

		if (key == "LeftX") { return StickAxis::LeftX; }
		if (key == "LeftY") { return StickAxis::LeftY; }
		if (key == "RightX") { return StickAxis::RightX; }
		if (key == "RightY") { return StickAxis::RightY; }

		//   知らない名前は「なし」として扱う。落とさない
		return StickAxis::None;
	}

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 初期化
//   既定を作ってから、設定ファイルがあれば上書きする
// ════════════════════════════════════════════════════════════════════
void InputActions::Initialize(const Input* input) {

	input_ = input;

	SetDefaults();

	//   ファイルが無ければ既定のまま。初回起動でも必ず動く
	LoadFromFile(kSettingsFilePath);
}


// ════════════════════════════════════════════════════════════════════
// 既定の割り当て
//   ここを書き換えれば、ゲーム側を触らずに操作が変わる
// ════════════════════════════════════════════════════════════════════
void InputActions::SetDefaults() {

	//   読み込み直しや「既定に戻す」でも呼ばれるので、必ず空にしてから
	actions_.clear();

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
// 軸がしきい値を越えた瞬間か
// ════════════════════════════════════════════════════════════════════
bool InputActions::IsAxisTriggered(std::string_view axisName, bool positive) const {

	const Action* action = Find(axisName);

	if (action == nullptr) {
		return false;
	}

	//   半分より倒したら「入った」とみなす
	//     小さすぎると揺れで反応し、大きすぎると倒し切らないと反応しない
	constexpr float kThreshold = 0.5f;

	const float current = GetAxis(axisName);

	if (positive) {
		return current >= kThreshold && action->previousValue < kThreshold;
	}

	return current <= -kThreshold && action->previousValue > -kThreshold;
}

// ════════════════════════════════════════════════════════════════════
// 前フレームの値を記録する
//   Input::Update() が keyPre_ に退避するのと、同じ役目・同じ位置
//     こちらを先に呼ぶことで、まだ新しい状態が来ていない＝前フレームの値になる
// ════════════════════════════════════════════════════════════════════
void InputActions::Update() {

	for (Action& action : actions_) {
		action.previousValue = GetAxis(action.name);
	}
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

// ════════════════════════════════════════════════════════════════════
// 設定画面
// ════════════════════════════════════════════════════════════════════
void InputActions::DrawSettingsWindow() {
#ifdef USE_IMGUI

	//   閉じられている（折りたたみ）なら中身は描かない
	//     Begin と End は必ず対で呼ぶ
	if (!ImGui::Begin("入力設定")) {
		ImGui::End();
		return;
	}

	//   待ち受け中なら、押されたものをここで拾う
	UpdateWaiting();

	ImGui::TextDisabled("パッド : %s",
		(input_ != nullptr && input_->IsPadConnected()) ? "接続中" : "未接続");

	if (ImGui::Button("保存")) {
		SaveToFile(kSettingsFilePath);
	}
	ImGui::SameLine();

	if (ImGui::Button("読み込み")) {
		LoadFromFile(kSettingsFilePath);
	}
	ImGui::SameLine();

	if (ImGui::Button("既定に戻す")) {
		SetDefaults();
	}

	ImGui::SameLine();
	ImGui::TextDisabled("%s", kSettingsFilePath);

	ImGui::Separator();

	for (size_t index = 0; index < actions_.size(); ++index) {

		Action& action = actions_[index];

		//   同じ見た目の部品が並ぶと ImGui が区別できないので、番号で分ける
		ImGui::PushID(static_cast<int>(index));

		if (ImGui::CollapsingHeader(action.name.c_str())) {

			//   いま実際にいくつになっているか
			ImGui::TextDisabled("いまの値 : %+.2f", GetAxis(action.name));

			const int actionIndex = static_cast<int>(index);

			DrawKeyList("キー ＋", action.keys, actionIndex, false);
			DrawPadList("パッド ＋", action.padButtons, actionIndex, false);

			//   −側は軸として使うときだけ意味がある
			ImGui::Separator();
			DrawKeyList("キー −", action.negativeKeys, actionIndex, true);
			DrawPadList("パッド −", action.negativePadButtons, actionIndex, true);

			ImGui::TextDisabled("スティック : %s", MakeStickAxisName(action.stickAxis));
		}

		ImGui::PopID();
	}

	ImGui::End();

#endif
}

// ════════════════════════════════════════════════════════════════════
// キーの並びを1行ぶん描く
// ════════════════════════════════════════════════════════════════════
void InputActions::DrawKeyList(const char* label, std::vector<uint8_t>& keys,
	int actionIndex, bool isNegative) {
#ifdef USE_IMGUI

	ImGui::PushID(label);
	ImGui::TextUnformatted(label);

	//   ボタンを押すとその場で消えるので、消したときは添字を進めない
	for (size_t i = 0; i < keys.size(); ) {

		ImGui::SameLine();
		ImGui::PushID(static_cast<int>(i));

		const std::string caption = MakeKeyName(keys[i]) + " ×";

		if (ImGui::SmallButton(caption.c_str())) {
			keys.erase(keys.begin() + static_cast<ptrdiff_t>(i));
		} else {
			++i;
		}

		ImGui::PopID();
	}

	//   いまこの行が待ち受け中かどうか
	const bool isWaiting = (waitingActionIndex_ == actionIndex)
		&& (waitingIsNegative_ == isNegative)
		&& !waitingIsPad_;

	ImGui::SameLine();

	if (ImGui::SmallButton(isWaiting ? "キーを押して..." : "＋")) {

		//   もう一度押したら取り消し
		waitingActionIndex_ = isWaiting ? -1 : actionIndex;
		waitingIsNegative_ = isNegative;
		waitingIsPad_ = false;
	}

	ImGui::PopID();

#endif
}

// ════════════════════════════════════════════════════════════════════
// パッドボタンの並びを1行ぶん描く
//   DrawKeyList と形は同じ。型と名前の作り方だけが違う
// ════════════════════════════════════════════════════════════════════
void InputActions::DrawPadList(const char* label, std::vector<uint16_t>& buttons,
	int actionIndex, bool isNegative) {
#ifdef USE_IMGUI

	ImGui::PushID(label);
	ImGui::TextUnformatted(label);

	for (size_t i = 0; i < buttons.size(); ) {

		ImGui::SameLine();
		ImGui::PushID(static_cast<int>(i));

		const std::string caption = MakePadButtonName(buttons[i]) + " ×";

		if (ImGui::SmallButton(caption.c_str())) {
			buttons.erase(buttons.begin() + static_cast<ptrdiff_t>(i));
		} else {
			++i;
		}

		ImGui::PopID();
	}

	const bool isWaiting = (waitingActionIndex_ == actionIndex)
		&& (waitingIsNegative_ == isNegative)
		&& waitingIsPad_;

	ImGui::SameLine();

	if (ImGui::SmallButton(isWaiting ? "ボタンを押して..." : "＋")) {

		waitingActionIndex_ = isWaiting ? -1 : actionIndex;
		waitingIsNegative_ = isNegative;
		waitingIsPad_ = true;
	}

	ImGui::PopID();

#endif
}

// ════════════════════════════════════════════════════════════════════
// 待ち受け中なら、押されたキー／ボタンを登録する
// ════════════════════════════════════════════════════════════════════
void InputActions::UpdateWaiting() {

	if (waitingActionIndex_ < 0 || input_ == nullptr) {
		return;
	}

	//   待っている間に割り当てが消されることもある
	if (static_cast<size_t>(waitingActionIndex_) >= actions_.size()) {
		waitingActionIndex_ = -1;
		return;
	}

	Action& action = actions_[static_cast<size_t>(waitingActionIndex_)];

	if (waitingIsPad_) {

		//   表に載っているボタンだけを調べる
		for (const PadButtonName& entry : kPadButtonNames) {

			if (!input_->TriggerPadButton(entry.button)) {
				continue;
			}

			std::vector<uint16_t>& list =
				waitingIsNegative_ ? action.negativePadButtons : action.padButtons;

			list.push_back(entry.button);
			waitingActionIndex_ = -1;
			return;
		}

		return;
	}

	//   キーは番号で並んでいるので、0 から順に全部見る
	//     0 番は「キー無し」なので 1 から
	for (int code = 1; code < 256; ++code) {

		const uint8_t key = static_cast<uint8_t>(code);

		if (!input_->TriggerKey(key)) {
			continue;
		}

		std::vector<uint8_t>& list =
			waitingIsNegative_ ? action.negativeKeys : action.keys;

		list.push_back(key);
		waitingActionIndex_ = -1;
		return;
	}
}

// ════════════════════════════════════════════════════════════════════
// ファイルに書き出す
// ════════════════════════════════════════════════════════════════════
bool InputActions::SaveToFile(const std::string& filePath) const {

	// ────────────────────────────────────────────────────────────────
	// ① 入れ物に詰める
	//    Json は「連想配列と配列を入れ子にできる箱」だと思えばよい
	// ────────────────────────────────────────────────────────────────
	Json root;
	root["version"] = kSettingsVersion;

	Json actionArray = Json::array();

	for (const Action& action : actions_) {

		Json item;
		item["name"] = action.name;

		//   vector はそのまま配列として入る
		item["keys"] = action.keys;
		item["negativeKeys"] = action.negativeKeys;
		item["padButtons"] = action.padButtons;
		item["negativePadButtons"] = action.negativePadButtons;

		item["stickAxis"] = ToStickAxisKey(action.stickAxis);

		actionArray.push_back(item);
	}

	root["actions"] = actionArray;

	// ────────────────────────────────────────────────────────────────
	// ② 書き出す
	// ────────────────────────────────────────────────────────────────
	const std::filesystem::path path(filePath);

	//   フォルダが無いと ofstream は静かに失敗する
	if (path.has_parent_path()) {
		std::filesystem::create_directories(path.parent_path());
	}

	std::ofstream file(path);

	if (!file) {
		return false;
	}

	//   4 は字下げの幅。人が読める形で書く（0 なら1行に詰まる）
	file << root.dump(4);

	return true;
}

// ════════════════════════════════════════════════════════════════════
// ファイルから読み込む
//   読めなければ何もしない。いまの割り当ては壊さない
// ════════════════════════════════════════════════════════════════════
bool InputActions::LoadFromFile(const std::string& filePath) {

	std::ifstream file(filePath);

	//   ファイルが無い。初回起動ではこれが普通
	if (!file) {
		return false;
	}

	// ────────────────────────────────────────────────────────────────
	// ① 解析する
	//    第3引数を false にすると、壊れていても例外を投げずに
	//    「捨てられた（discarded）」という状態を返してくる
	// ────────────────────────────────────────────────────────────────
	const Json root = Json::parse(file, nullptr, false);

	if (root.is_discarded() || !root.contains("actions")) {
		return false;
	}

	// ────────────────────────────────────────────────────────────────
	// ② いったん別の入れ物に組み立てる
	//    途中で中身が足りなくても、いまの割り当てが壊れないようにする
	// ────────────────────────────────────────────────────────────────
	std::vector<Action> loaded;

	for (const Json& item : root["actions"]) {

		//   名前が無い項目は、何の割り当てか分からないので飛ばす
		if (!item.contains("name")) {
			continue;
		}

		Action action{};
		action.name = item["name"].get<std::string>();

		//   value は「あればそれ、無ければ第2引数」を返す
		//     古いファイルに新しい項目が無くても落ちない
		action.keys = item.value("keys", std::vector<uint8_t>{});
		action.negativeKeys = item.value("negativeKeys", std::vector<uint8_t>{});
		action.padButtons = item.value("padButtons", std::vector<uint16_t>{});
		action.negativePadButtons =
			item.value("negativePadButtons", std::vector<uint16_t>{});

		action.stickAxis = ToStickAxis(item.value("stickAxis", std::string("None")));

		loaded.push_back(action);
	}

	//   1つも読めなければ、ファイルが実質空。既定を残す
	if (loaded.empty()) {
		return false;
	}

	// ────────────────────────────────────────────────────────────────
	// ③ 全部そろってから、まとめて差し替える
	// ────────────────────────────────────────────────────────────────
	actions_ = std::move(loaded);

	//   待ち受けの番号が、新しい表の範囲外を指しているかもしれない
	waitingActionIndex_ = -1;

	return true;
}