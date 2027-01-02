#include "AudioSource.h"

#include "EngineContext.h"
#include "GameObject.h"
#include "Scene.h"

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "EditorField.h"
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// 初期化
//   ここで読み込んでおく
//     鳴らす瞬間に読むと、そのフレームだけ引っかかる
// ════════════════════════════════════════════════════════════════════
void AudioSource::Initialize() {

	RefreshSound();
	RefreshSubscription();
}

// ════════════════════════════════════════════════════════════════════
// 動き始めたとき
//   OnEnable にしてあるので、止めて再び有効にすれば鳴り直す
// ════════════════════════════════════════════════════════════════════
void AudioSource::OnEnable() {

	if (playOnStart_) {
		Play();
	}
}

// ════════════════════════════════════════════════════════════════════
// 消えるとき
//   登録を外さないと、消えたあとに自分を呼ばれる
//     ラムダが this を覚えているので、解放済みの場所に触れる
// ════════════════════════════════════════════════════════════════════
void AudioSource::OnDestroy() {

	if (Scene* scene = GetOwner()->GetScene()) {
		scene->GetEvents().Unsubscribe(subscriptionId_);
	}

	subscriptionId_ = 0;
}

// ════════════════════════════════════════════════════════════════════
// 鳴らす
// ════════════════════════════════════════════════════════════════════
void AudioSource::Play() {

	if (handle_ == AudioManager::kInvalidHandle) {
		return;
	}

	AudioManager* audio = GetContext().audioManager;

	if (audio == nullptr) {
		return;
	}

	//   違いはループするかどうかだけ
	if (isLoop_) {
		audio->PlayBGM(handle_, volume_);
	} else {
		audio->PlaySE(handle_, volume_);
	}
}

// ════════════════════════════════════════════════════════════════════
// 止める
// ════════════════════════════════════════════════════════════════════
void AudioSource::Stop() {

	if (!isLoop_) {
		return;
	}

	if (AudioManager* audio = GetContext().audioManager) {
		audio->StopBGM();
	}
}

// ════════════════════════════════════════════════════════════════════
// 設定を変える窓口
//   値を入れるだけでなく、関係するものを必ず作り直す
// ════════════════════════════════════════════════════════════════════
void AudioSource::SetSoundPath(const std::string& path) {

	soundPath_ = path;
	RefreshSound();
}

void AudioSource::SetPlayOnEvent(const std::string& eventName) {

	playOnEvent_ = eventName;
	RefreshSubscription();
}

// ════════════════════════════════════════════════════════════════════
// パスから読み込み直す
//   同じパスなら AudioManager が読み込み済みのものを返す
// ════════════════════════════════════════════════════════════════════
void AudioSource::RefreshSound() {

	handle_ = AudioManager::kInvalidHandle;

	if (soundPath_.empty()) {
		return;
	}

	if (AudioManager* audio = GetContext().audioManager) {
		handle_ = audio->Load(soundPath_);
	}
}

// ════════════════════════════════════════════════════════════════════
// 聞くイベント名を付け直す
// ════════════════════════════════════════════════════════════════════
void AudioSource::RefreshSubscription() {

	Scene* scene = GetOwner()->GetScene();

	if (scene == nullptr) {
		return;
	}

	EventBus& events = scene->GetEvents();

	//   前の登録を必ず外す。外さないと、名前を変えるたびに増えていく
	events.Unsubscribe(subscriptionId_);
	subscriptionId_ = 0;

	if (playOnEvent_.empty()) {
		return;
	}

	//   起きたことの中身は使わないので、引数に名前を書かない
	subscriptionId_ = events.Subscribe(playOnEvent_, [this](const GameEvent&) {
		Play();
		});
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void AudioSource::DrawInspector() {
#ifdef USE_IMGUI

	//   打ちかけの文字列で読みに行かないよう、確定したときだけ作り直す
	if (EditorField::InputTextCommitted("ファイル", soundPath_)) {
		RefreshSound();
	}

	ImGui::TextDisabled("%s",
		(handle_ != AudioManager::kInvalidHandle) ? "読み込み済み" : "読み込めていません");

	ImGui::Separator();

	ImGui::DragFloat("音量", &volume_, 0.01f, 0.0f, 1.0f, "%.2f");
	ImGui::Checkbox("ループ（BGM）", &isLoop_);
	ImGui::Checkbox("動き始めたら鳴らす", &playOnStart_);

	ImGui::Separator();

	if (EditorField::InputTextCommitted("鳴らすイベント名", playOnEvent_)) {
		RefreshSubscription();
	}

	if (ImGui::Button("試しに鳴らす")) {
		Play();
	}

	ImGui::SameLine();
	if (ImGui::Button("止める")) {
		Stop();
	}

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
//   ハンドルと登録番号は書かない。どちらも実行中だけの番号
//   読み戻したら、パスと名前から作り直す
// ════════════════════════════════════════════════════════════════════
void AudioSource::Serialize(Json& out) const {

	out["soundPath"] = soundPath_;
	out["playOnEvent"] = playOnEvent_;
	out["volume"] = volume_;
	out["isLoop"] = isLoop_;
	out["playOnStart"] = playOnStart_;
}

void AudioSource::Deserialize(const Json& in) {

	soundPath_ = in.value("soundPath", soundPath_);
	playOnEvent_ = in.value("playOnEvent", playOnEvent_);
	volume_ = in.value("volume", volume_);
	isLoop_ = in.value("isLoop", isLoop_);
	playOnStart_ = in.value("playOnStart", playOnStart_);

	//   値を入れただけでは何も起きない。必ず作り直す
	RefreshSound();
	RefreshSubscription();
}