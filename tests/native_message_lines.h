#pragma once
// Stock's own message lines in a test without game data: they are measured with a font, so there has to be
// one, and whoever tests what was said reads it here.
#include "Font.h"
#include "Font Control.h"
#include "MemMan.h"
#include "ScreenMessageObserver.h"
#include "message.h"

#include <string>
#include <vector>

extern HVOBJECT FontObjs[MAX_FONTS];

class NativeMessageLines final
{
public:
	NativeMessageLines() = default;
	NativeMessageLines(const NativeMessageLines&) = delete;
	NativeMessageLines& operator=(const NativeMessageLines&) = delete;
	~NativeMessageLines() { stop(); }
	// After InitializeMemoryManager.
	bool start()
	{
		if (!InitializeMemoryManager()) return false;
		auto* const table = CreateEnglishTransTable();
		if (!table) return false;
		glyphs_.resize(table->usNumberOfSymbols);
		if (!InitializeFontManager(8, table)) return false;
		MemFree(table);
		for (auto& glyph : glyphs_) { glyph.usWidth = 6; glyph.usHeight = 10; }
		font_.usNumberOfObjects = static_cast<UINT16>(glyphs_.size());
		font_.pETRLEObject = glyphs_.data();
		tiny_ = TINYFONT1; small_ = FONT10ARIAL;
		FontObjs[0] = &font_; TINYFONT1 = 0; FONT10ARIAL = 0;
		SetScreenMessageObserver([](UINT16, UINT8, const CHAR16* text) { said().push_back(text); });
		SetScreenFeedbackObserver([](const CHAR16* text) { said().push_back(text); });
		return running_ = true;
	}
	void stop()
	{
		if (!running_) return;
		running_ = false;
		SetScreenMessageObserver(nullptr);
		SetScreenFeedbackObserver(nullptr);
		ClearTacticalMessageQueue();
		FreeGlobalMessageList();
		FontObjs[0] = nullptr; TINYFONT1 = tiny_; FONT10ARIAL = small_;
		ShutdownFontManager();
		said().clear();
	}
	static std::vector<std::wstring>& said()
	{
		static std::vector<std::wstring> lines;
		return lines;
	}
private:
	std::vector<ETRLEObject> glyphs_;
	SGPVObject font_{};
	decltype(TINYFONT1) tiny_{};
	decltype(FONT10ARIAL) small_{};
	bool running_ = false;
};
