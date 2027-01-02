#pragma once

#include <cstdint>
#include <string>

#include "AudioManager.h"   // kInvalidHandle
#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// 音を鳴らすコンポーネント
//   鳴らす指示は3通り
//     ① 動き始めたとき（playOnStart_）
//     ② 決まった名前のイベントが来たとき（playOnEvent_）
//     ③ コードから Play() を呼んだとき
//
//   ②があるので、たいていの音はコードを書かずに足せる
//     オブジェクトを置いて、ファイルとイベント名を入れるだけ
//
//   音そのものは AudioManager が持つ
//     ここが持つのは「どれを、どう鳴らすか」だけ
// ════════════════════════════════════════════════════════════════════
class AudioSource : public Component {
public:
	// ───── Component の実装 ─────
	void Initialize() override;
	void OnEnable() override;
	void OnDestroy() override;
	void DrawInspector() override;
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "AudioSource"; }

	// ───── 自分固有の機能 ─────

	/// <summary>いま鳴らす</summary>
	void Play();

	/// <summary>止める（ループのときだけ意味がある）</summary>
	///   効果音は1つずつ止められない。AudioManager が BGM しか覚えていないため
	void Stop();

	const std::string& GetSoundPath() const { return soundPath_; }
	void SetSoundPath(const std::string& path);

	/// <summary>この名前のイベントが来たら鳴る。空なら何も聞かない</summary>
	const std::string& GetPlayOnEvent() const { return playOnEvent_; }
	void SetPlayOnEvent(const std::string& eventName);

private:
	/// <summary>パスから読み込み直して、ハンドルを取り直す</summary>
	void RefreshSound();

	/// <summary>聞くイベント名を付け直す</summary>
	///   前の登録を外してから付ける。二重に鳴らないようにするため
	void RefreshSubscription();

	// 鳴らすファイル。これが保存される（ハンドルは実行中だけの番号）
	std::string soundPath_;

	// 聞くイベントの名前。空なら聞かない
	std::string playOnEvent_;

	float volume_ = 1.0f;

	// ループするか。true なら BGM 扱いになり、1つだけしか鳴らない
	bool isLoop_ = false;

	// 動き始めたときに自動で鳴らすか
	bool playOnStart_ = false;

	// ───── 実行中だけの値（保存しない） ─────

	// AudioManager が配った番号
	uint32_t handle_ = AudioManager::kInvalidHandle;

	// 掲示板の登録番号。0 なら登録していない
	uint32_t subscriptionId_ = 0;
};