#include "AudioManager.h"

#include <cassert>

#include <mfapi.h>

#include "AudioLoader.h"

#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "mfplat.lib")   // MFStartup / MFShutdown

// ════════════════════════════════════════════════════════════════════
// 初期化
// ════════════════════════════════════════════════════════════════════
void AudioManager::Initialize() {

	//   ローカルファイルしか扱わないので、ネットワーク機能の初期化を省く
	if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET))) {
		assert(false);
		return;
	}

	if (FAILED(XAudio2Create(&xAudio2_, 0, XAUDIO2_DEFAULT_PROCESSOR))) {
		assert(false);
		return;
	}

	//   全ての音の最終的な出口。ここを通らずに鳴る音は無い
	if (FAILED(xAudio2_->CreateMasteringVoice(&masterVoice_))) {
		assert(false);
		return;
	}
}

// ════════════════════════════════════════════════════════════════════
// 後始末
//   順番が重要。鳴っている最中に波形データを消すと異常終了する
// ════════════════════════════════════════════════════════════════════
void AudioManager::Finalize() {

	// ① 鳴っているものを全部止める（BGM も含む）
	StopAll();

	// ② マスターボイスは xAudio2_ が壊す。こちらは手放すだけ
	masterVoice_ = nullptr;

	// ③ XAudio2 を手放す
	xAudio2_.Reset();

	// ④ ここまで来てから波形データを捨てる
	sounds_.clear();

	// ⑤ Media Foundation の終了。Initialize の MFStartup と対
	MFShutdown();
}

// ════════════════════════════════════════════════════════════════════
// 読み込み
//   同じパスを何度渡しても、ファイルを読むのは1回だけ
// ════════════════════════════════════════════════════════════════════
uint32_t AudioManager::Load(const std::string& filePath) {

	// ① 読み込み済みなら、その添字を返す
	for (uint32_t i = 0; i < static_cast<uint32_t>(sounds_.size()); ++i) {
		if (sounds_[i].filePath == filePath) {
			return i;
		}
	}

	// ② 読み込む（形式の違いは AudioLoader が吸収する）
	SoundData soundData = AudioLoader::Load(filePath);

	if (!soundData.IsValid()) {
		return kInvalidHandle;
	}

	// ③ 一覧に加える。添字がそのままハンドルになる
	Entry entry{};
	entry.filePath = filePath;
	entry.data = std::move(soundData);

	const uint32_t handle = static_cast<uint32_t>(sounds_.size());
	sounds_.push_back(std::move(entry));

	return handle;
}

// ════════════════════════════════════════════════════════════════════
// ソースボイスを1つ作って鳴らし始める
//   波形は読み込み済みのものを「指すだけ」。コピーしない
//   効果音と BGM の違いは loop だけなので、ここにまとめる
// ════════════════════════════════════════════════════════════════════
IXAudio2SourceVoice* AudioManager::CreateVoice(uint32_t handle, float volume, bool loop) {

	//   kInvalidHandle もここで弾かれる（size より必ず大きいため）
	if (handle >= sounds_.size() || xAudio2_ == nullptr) {
		return nullptr;
	}

	const SoundData& soundData = sounds_[handle].data;

	// ① この波形の形式に合わせた再生装置を1つ作る
	IXAudio2SourceVoice* voice = nullptr;

	if (FAILED(xAudio2_->CreateSourceVoice(&voice, &soundData.format))) {
		assert(false);
		return nullptr;
	}

	// ② 鳴らす波形を渡す
	XAUDIO2_BUFFER buffer{};
	buffer.pAudioData = soundData.buffer.data();
	buffer.AudioBytes = static_cast<UINT32>(soundData.buffer.size());
	buffer.Flags = XAUDIO2_END_OF_STREAM;

	//   終わりまで来たら先頭へ戻る。止めるまで終わらない
	if (loop) {
		buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
	}

	if (FAILED(voice->SubmitSourceBuffer(&buffer))) {
		voice->DestroyVoice();
		assert(false);
		return nullptr;
	}

	// ③ 音量を決めてから鳴らし始める
	voice->SetVolume(volume);
	voice->Start();

	return voice;
}

// ════════════════════════════════════════════════════════════════════
// 効果音
//   何個でも重ねられる。鳴り終わったものは次の再生時に片付く
// ════════════════════════════════════════════════════════════════════
void AudioManager::PlaySE(uint32_t handle, float volume) {

	//   先に片付ける。放っておくと鳴らすたびにボイスが増え続ける
	RemoveFinishedVoices();

	if (IXAudio2SourceVoice* voice = CreateVoice(handle, volume, false)) {
		activeVoices_.push_back(voice);
	}
}

// ════════════════════════════════════════════════════════════════════
// BGM
//   1つだけ。鳴っていれば止めてから差し替える
// ════════════════════════════════════════════════════════════════════
void AudioManager::PlayBGM(uint32_t handle, float volume) {

	StopBGM();

	bgmVoice_ = CreateVoice(handle, volume, true);
}

// ════════════════════════════════════════════════════════════════════
// BGM を止める
//   何度呼んでも安全。鳴っていなければ何もしない
// ════════════════════════════════════════════════════════════════════
void AudioManager::StopBGM() {

	if (bgmVoice_ == nullptr) {
		return;
	}

	bgmVoice_->Stop();
	bgmVoice_->DestroyVoice();
	bgmVoice_ = nullptr;
}

// ════════════════════════════════════════════════════════════════════
// 全部止める
//   シーンの切り替えや終了時に使う
// ════════════════════════════════════════════════════════════════════
void AudioManager::StopAll() {

	StopBGM();

	for (IXAudio2SourceVoice* voice : activeVoices_) {
		voice->Stop();
		voice->DestroyVoice();
	}
	activeVoices_.clear();
}

// ════════════════════════════════════════════════════════════════════
// 全体の音量
//   マスターボイスは全ての音の出口なので、ここを下げれば全部下がる
// ════════════════════════════════════════════════════════════════════
void AudioManager::SetMasterVolume(float volume) {

	if (masterVoice_ == nullptr) {
		return;
	}

	masterVoice_->SetVolume(volume);
}

float AudioManager::GetMasterVolume() const {

	if (masterVoice_ == nullptr) {
		return 0.0f;
	}

	float volume = 0.0f;
	masterVoice_->GetVolume(&volume);

	return volume;
}

// ════════════════════════════════════════════════════════════════════
// 鳴り終わったソースボイスを取り除く
//   印を付けてから取り除く形は、このエンジンで4回目
// ════════════════════════════════════════════════════════════════════
void AudioManager::RemoveFinishedVoices() {

	// ① 鳴り終わったものを壊して、印として nullptr にする
	for (IXAudio2SourceVoice*& voice : activeVoices_) {

		XAUDIO2_VOICE_STATE state{};
		voice->GetState(&state);

		//   積んだ波形が残っていなければ、鳴り終わっている
		if (state.BuffersQueued == 0) {
			voice->DestroyVoice();
			voice = nullptr;
		}
	}

	// ② 印が付いたものを取り除く
	std::erase(activeVoices_, nullptr);
}