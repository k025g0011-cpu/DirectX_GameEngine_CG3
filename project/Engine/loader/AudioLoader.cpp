#include "AudioLoader.h"

#include <filesystem>

#include <Windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl.h>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")   // MFMediaType_Audio などの GUID の実体

using Microsoft::WRL::ComPtr;

namespace {

	// ────────────────────────────────────────────────────────────────
	// 失敗したときの共通処理
	//   出力ウィンドウに理由を出し、空の SoundData を返す
	//
	//   assert で止めない
	//     ファイルが無い・パスの打ち間違い・対応していない形式は、
	//     コードのバグではなく「使い方」の問題
	//     エディタで名前を打っている最中にも起きるので、止めると作業が消える
	//   呼ぶ側（AudioManager::Load）が IsValid() で受け止める
	// ────────────────────────────────────────────────────────────────
	SoundData Fail(const std::string& filePath, const char* reason) {

		const std::string message =
			"AudioLoader: failed to load \"" + filePath + "\"\n"
			"  reason: " + reason + "\n";

		OutputDebugStringA(message.c_str());

		return {};
	}

	//   音声ストリームは1本目だけ使う。毎回同じ値を書くので定数にする
	constexpr DWORD kFirstAudioStream =
		static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 読み込み本体
// ════════════════════════════════════════════════════════════════════
SoundData AudioLoader::Load(const std::string& filePath) {

	// ────────────────────────────────────────────────────────────────
	// ① ソースリーダーを作る
	//   MF はワイド文字列でパスを受け取る
	//     path::c_str() は Windows では const wchar_t* を返すので、
	//     文字列変換を挟まずそのまま渡せる
	//   相対パスでも通るが、絶対パスにしておくほうが確実
	// ────────────────────────────────────────────────────────────────
	const std::filesystem::path fullPath = std::filesystem::absolute(filePath);

	ComPtr<IMFSourceReader> reader;

	if (FAILED(MFCreateSourceReaderFromURL(fullPath.c_str(), nullptr, &reader))) {
		return Fail(filePath, "MFCreateSourceReaderFromURL");
	}

	// ────────────────────────────────────────────────────────────────
	// ② 出力を PCM に指定する
	//   「圧縮されていても展開して、非圧縮の波形で渡して」という依頼
	// ────────────────────────────────────────────────────────────────
	ComPtr<IMFMediaType> pcmType;

	if (FAILED(MFCreateMediaType(&pcmType))) {
		return Fail(filePath, "MFCreateMediaType");
	}

	pcmType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
	pcmType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);

	if (FAILED(reader->SetCurrentMediaType(kFirstAudioStream, nullptr, pcmType.Get()))) {
		return Fail(filePath, "SetCurrentMediaType");
	}

	// ────────────────────────────────────────────────────────────────
	// ③ 実際に適用された形式を取り直す
	//   組み合わせによっては依頼どおりにならないことがあるので、
	//   「頼んだ形式」ではなく「実際の形式」を使う
	// ────────────────────────────────────────────────────────────────
	ComPtr<IMFMediaType> outputType;

	if (FAILED(reader->GetCurrentMediaType(kFirstAudioStream, &outputType))) {
		return Fail(filePath, "GetCurrentMediaType");
	}

	WAVEFORMATEX* waveFormat = nullptr;

	if (FAILED(MFCreateWaveFormatExFromMFMediaType(outputType.Get(), &waveFormat, nullptr))) {
		return Fail(filePath, "MFCreateWaveFormatExFromMFMediaType");
	}

	SoundData soundData{};
	soundData.format = *waveFormat;

	//   MF が確保したメモリなので、専用の関数で返す
	//     delete でも free でもない。確保した人に合わせる
	CoTaskMemFree(waveFormat);

	// ────────────────────────────────────────────────────────────────
	// ④ 波形を最後まで読んでつなぐ
	//   1回の ReadSample で届くのは数ミリ秒ぶん
	// ────────────────────────────────────────────────────────────────
	while (true) {

		ComPtr<IMFSample> sample;
		DWORD streamIndex = 0;
		DWORD flags = 0;
		LONGLONG timeStamp = 0;

		if (FAILED(reader->ReadSample(
			kFirstAudioStream, 0, &streamIndex, &flags, &timeStamp, &sample))) {
			return Fail(filePath, "ReadSample");
		}

		//   末尾まで来たら終わり
		if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
			break;
		}

		//   中身が無い回もある（エラーではない）
		if (sample == nullptr) {
			continue;
		}

		ComPtr<IMFMediaBuffer> mediaBuffer;

		if (FAILED(sample->ConvertToContiguousBuffer(&mediaBuffer))) {
			return Fail(filePath, "ConvertToContiguousBuffer");
		}

		BYTE* data = nullptr;
		DWORD maxLength = 0;
		DWORD currentLength = 0;

		//   Lock は ID3D12Resource::Map と同じ性格。使い終わったら Unlock する
		if (FAILED(mediaBuffer->Lock(&data, &maxLength, &currentLength))) {
			return Fail(filePath, "IMFMediaBuffer::Lock");
		}

		soundData.buffer.insert(soundData.buffer.end(), data, data + currentLength);

		mediaBuffer->Unlock();
	}

	return soundData;
}