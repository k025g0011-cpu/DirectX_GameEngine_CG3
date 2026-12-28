#pragma once

#include <vector>

#include <Windows.h>   // BYTE
#include <mmreg.h>     // WAVEFORMATEX
//   WAVEFORMATEX は Windows.h 本体ではなく mmreg.h にある
//     WIN32_LEAN_AND_MEAN が定義されていると自動では読み込まれないので、
//     使う側が明示的にインクルードする

// ════════════════════════════════════════════════════════════════════
// 展開済みの音声データ
//   ModelData と同じ性格：読み込んだ結果を入れるだけの箱
//   XAudio2 のことは知らない（鳴らす側が、この中身を見て鳴らす）
//
//   mp3 や aac であっても、ここに入っている時点では
//   展開済みの PCM（非圧縮の波形）になっている
//     ファイルサイズは小さくなるが、メモリ使用量は wav と変わらない
// ════════════════════════════════════════════════════════════════════
struct SoundData {

	// 波形の形式（モノラル／ステレオ、サンプリングレート、量子化ビット数など）
	//   鳴らすときに、この形式どおりの再生装置を用意してもらう
	WAVEFORMATEX format{};

	// 波形そのもの
	//   最後まで読まないと全体の大きさが分からないので vector にする
	std::vector<BYTE> buffer;

	/// <summary>読み込みに成功しているか</summary>
	///   失敗したときは buffer が空のまま返ってくる
	bool IsValid() const { return !buffer.empty(); }
};