#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <wrl.h>
#include <xaudio2.h>

#include "SoundData.h"

// ════════════════════════════════════════════════════════════════════
// 音の所有と再生
//   ModelManager と同じ性格：読み込んだものを持ち、名前で使い回す
//   ・読み込みは AudioLoader に任せる（自分はファイル形式を知らない）
//   ・再生は XAudio2 で行う
//
//   読み込みと再生が別の関数になっている
//     Load でハンドルを受け取り、Play はそのハンドルを使う
//     鳴らすたびにファイルを読みに行かないので、ゲーム中に処理落ちしない
// ════════════════════════════════════════════════════════════════════
class AudioManager {
public:
	/// <summary>読み込みに失敗したときに返るハンドル</summary>
	static constexpr uint32_t kInvalidHandle = UINT32_MAX;

	AudioManager() = default;

	// コピー禁止（XAudio2 のインスタンスを複製できない）
	AudioManager(const AudioManager&) = delete;
	AudioManager& operator=(const AudioManager&) = delete;

	/// <summary>Media Foundation と XAudio2 を初期化する</summary>
	void Initialize();

	/// <summary>後始末。鳴らすのをやめてから波形を捨てる</summary>
	void Finalize();

	/// <summary>音声ファイルを読み込む。読み込み済みなら使い回す</summary>
	///   ゲームが始まる前に呼んでおくこと
	/// <returns>Play に渡すハンドル。失敗なら kInvalidHandle</returns>
	uint32_t Load(const std::string& filePath);

	/// <summary>効果音として鳴らす</summary>
	///   何個でも重ねて鳴らせる。鳴り終わると自動で片付く
	/// <param name="volume">0.0 で無音、1.0 でそのまま</param>
	void PlaySE(uint32_t handle, float volume = 1.0f);

	/// <summary>BGM として鳴らす（ループする）</summary>
	///   BGM は1つだけ。すでに鳴っていれば止めてから差し替える
	void PlayBGM(uint32_t handle, float volume = 1.0f);

	/// <summary>BGM を止める</summary>
	void StopBGM();

	/// <summary>鳴っている音を全部止める（シーン切り替えなどで使う）</summary>
	void StopAll();

	/// <summary>全体の音量。0.0 で無音、1.0 でそのまま</summary>
	void  SetMasterVolume(float volume);
	float GetMasterVolume() const;

	/// <summary>読み込み済みの音の数（デバッグ表示用）</summary>
	uint32_t GetSoundCount() const { return static_cast<uint32_t>(sounds_.size()); }

private:
	/// <summary>ソースボイスを1つ作って鳴らし始める</summary>
	///   効果音と BGM で中身が同じなので、ここにまとめる
	/// <param name="loop">true なら終わりまで来たら先頭へ戻る</param>
	/// <returns>作ったボイス。失敗したら nullptr</returns>
	IXAudio2SourceVoice* CreateVoice(uint32_t handle, float volume, bool loop);

	/// <summary>鳴り終わったソースボイスを壊して取り除く</summary>
	void RemoveFinishedVoices();

	// ───── 1つぶんの音 ─────
	struct Entry {
		std::string filePath;   // 読み込み済みかどうかの判定に使う
		SoundData   data;
	};

	Microsoft::WRL::ComPtr<IXAudio2> xAudio2_;

	//   Release() を持たないので ComPtr では管理できない
	//     xAudio2_ の解放と同時に無効になる。自分で delete してはいけない
	IXAudio2MasteringVoice* masterVoice_ = nullptr;

	// 読み込み済みの音。ハンドル ＝ この配列の添字
	std::vector<Entry> sounds_;

	// いま鳴っている効果音のソースボイス
	//   再生ごとに1つ作るので、鳴り終わったものを片付ける必要がある
	std::vector<IXAudio2SourceVoice*> activeVoices_;

	// BGM のソースボイス（鳴っていなければ nullptr）
	//   ループするので勝手に終わらない。activeVoices_ には入れない
	//     入れると「鳴り終わったか」の判定に永遠に引っかからない
	IXAudio2SourceVoice* bgmVoice_ = nullptr;
};