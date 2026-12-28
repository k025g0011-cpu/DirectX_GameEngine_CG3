#pragma once

#include <string>

#include "SoundData.h"   // 値で返すので実体が必要

// ════════════════════════════════════════════════════════════════════
// 音声ファイルを読み込んで、展開済みの SoundData にする
//   AssimpLoader と同じ性格：ファイル1つ → データ1つ に変換するだけ
//   どこにも保存しないし、XAudio2 のことも知らない
//
//   Media Foundation を使うので、wav / mp3 / aac を同じ手順で読める
//     自前で wav を解析する必要は無い（教材 07_00 の48ページも同じ方針）
//
//   使う前に MFStartup() が済んでいる必要がある
// ════════════════════════════════════════════════════════════════════
class AudioLoader {
public:
	/// <summary>音声ファイルを読み込む</summary>
	///   失敗しても落とさず、buffer が空の SoundData を返す
	/// <param name="filePath">resources/audio/fanfare.wav のような相対パス</param>
	static SoundData Load(const std::string& filePath);

	// 道具箱なのでインスタンスは作らせない
	AudioLoader() = delete;
};