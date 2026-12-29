#include "CoopClientSpeech.h"

#include "CoopClientBook.h"
#include "CoopClientShop.h"
#include "FullEngineCoopClientHoverPolicy.h"
#include "FullEngineCoopClientPresentationPortraits.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientRuntime.h"
#include "FullEngineCoopClientTalkPanel.h"

#include "Dialogue Control.h"
#include "english.h"
#include "FileMan.h"
#include "Font Control.h"
#include "GameSettings.h"
#include "GAP.H"
#include "Interface.h"
#include "input.h"
#include "local.h"
#include "MercTextBox.h"
#include "renderworld.h"
#include "Sound Control.h"
#include "soundman.h"
#include "Utilities.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "WordWrap.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using CoopSession::CoopBookChapter;
using CoopSession::CoopLineKind;
using CoopSession::CoopSpokenLine;

namespace
{
// Stock's places (Dialogue Control.cpp: HandleTacticalSpeechUI, HandleTacticalTextUI,
// HandleExternNPCSpeechFace, DisplayTextForExternalNPC) and RenderFaceOverlay's layout.
constexpr std::int32_t FaceBoxX = 10, SpeechBoxY = 20, TextBoxX = 110, MapTextBesideFace = 97;
constexpr std::int32_t FaceBoxWidth = 99, FaceBoxHeight = 98, FaceInBoxX = 14, FaceInBoxY = 6;
constexpr std::uint16_t TextBoxWidth = 200;
// InternalShutupaYoFace and ShutDownQuoteBox: nobody clicks a line away faster.
constexpr std::uint64_t LineStays = 500, BoxStays = 300;
// SetupFinalTalkingDelay.
constexpr std::uint64_t LineLingers = 300;
constexpr std::uint64_t LetterTime = 60;
// A sound that never ends must not keep the others from talking.
constexpr std::uint64_t SoundTooLong = 10000;

struct Rect
{
	std::int32_t x = 0, y = 0, width = 0, height = 0;
	bool contains(std::int32_t atX, std::int32_t atY) const noexcept
	{
		return width > 0 && height > 0 && atX >= x && atX <= x + width && atY >= y && atY <= y + height;
	}
	bool operator==(const Rect& other) const noexcept
	{
		return x == other.x && y == other.y && width == other.width && height == other.height;
	}
};

// Stock's words box (PrepareMercPopupBox), prepared again when the words change or when
// another screen released it.
struct WordsBox
{
	INT32 id = -1;
	std::wstring text;
	UINT16 width = 0, height = 0;

	void release() noexcept
	{
		if (id != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(id));
		id = -1;
		text.clear();
		width = height = 0;
	}
	bool prepare(const std::wstring& words)
	{
		if (id != -1 && text == words) return true;
		release();
		std::vector<CHAR16> buffer(words.begin(), words.end());
		buffer.push_back(L'\0');
		id = PrepareMercPopupBox(-1, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, buffer.data(),
			TextBoxWidth, 0, 0, 0, &width, &height);
		if (id == -1) return false;
		text = words;
		return true;
	}
	// Where it was drawn; no size when it was not.
	Rect draw(std::int32_t x, std::int32_t y) noexcept
	{
		if (id == -1) return {};
		if (RenderMercPopUpBoxFromIndex(id, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER))
			return {x, y, width, height};
		id = -1;
		text.clear();
		return {};
	}
};

struct Picture
{
	UINT32 id = 0;
	bool loaded = false, tried = false;
	std::string file;

	void release() noexcept
	{
		if (loaded) DeleteVideoObjectFromIndex(id);
		*this = {};
	}
	bool load(const std::string& name)
	{
		if (tried && file == name) return loaded;
		release();
		tried = true;
		file = name;
		VOBJECT_DESC description{};
		description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
		std::vector<char> path(name.begin(), name.end());
		path.push_back('\0');
		FilenameForBPP(path.data(), description.ImageFile);
		if (!GraphicFileExists(description.ImageFile) || AddVideoObject(&description, &id) == FALSE) return false;
		loaded = true;
		const HVOBJECT object = get();
		if (object && object->pETRLEObject && object->usNumberOfObjects > 0) return true;
		DeleteVideoObjectFromIndex(id);
		loaded = false;
		return false;
	}
	HVOBJECT get() const noexcept
	{
		HVOBJECT object = nullptr;
		return loaded && GetVideoObject(&object, id) ? object : nullptr;
	}
};

struct Speech
{
	CoopSession::CoopSpeechEar ear;
	std::uint64_t seen = 0;
	std::vector<TacticalEntityId> muted;

	// The line a face says now.
	std::uint64_t began = 0;
	bool voiced = false;     // a voice was heard, so the words need the player's leave
	bool quiet = false;      // voice or words are through
	std::uint64_t quietSince = 0;
	std::size_t nextVoice = 0;
	UINT32 sound = NO_SAMPLE;
	AudioGapList gaps{};
	CoopClientFaceMoves moves;
	// The last line of the talk panel: its face goes on blinking after it.
	CoopSpokenLine panel;
	CoopClientFaceMoves panelMoves;

	// The box over somebody.
	std::uint32_t boxNumber = 0;
	std::uint64_t boxBegan = 0;
	bool boxPlaced = false, boxOutOfView = false;
	std::int32_t boxX = 0, boxY = 0;

	// What the server still has to be told.
	std::uint32_t endOrder = 0;

	WordsBox words, boxWords;
	std::string faceFile;
	Picture face, frameWithBars, frame, bars;
	Rect faceAt, wordsAt, boxAt;
	int pressed = 0; // 1 = the line's boxes, 2 = the box over somebody
	UINT32 keyHeld = 0;
	std::minstd_rand dice{std::random_device{}()};
};

Speech& State()
{
	static Speech speech;
	return speech;
}

auto Roll()
{
	return [](std::uint32_t below) { return static_cast<std::uint32_t>(State().dice() % below); };
}

std::uint64_t Now() noexcept { return FullEngineCoopClientMessageClock(); }

void StopVoice() noexcept
{
	Speech& speech = State();
	if (speech.sound != NO_SAMPLE && SoundIsPlaying(speech.sound)) SoundStop(speech.sound);
	if (speech.gaps.pHead) AudioGapListDone(&speech.gaps);
	speech.gaps = {};
	speech.sound = NO_SAMPLE;
}

// The next voice file of the line that this machine has, whatever format it has it in.
bool PlayNextVoice(const CoopSpokenLine& line)
{
	Speech& speech = State();
	while (speech.nextVoice < line.voices.size())
	{
		const std::string& voice = line.voices[speech.nextVoice++];
		std::array<CHAR8, 128> file{};
		std::snprintf(file.data(), file.size(), "%s", voice.c_str());
		if (!FileExists(file.data()))
		{
			std::array<CHAR8, 128> stem = file;
			if (char* const dot = std::strrchr(stem.data(), '.')) *dot = '\0';
			if (!SoundFileExists(stem.data(), file.data(), file.size())) continue;
		}
		speech.sound = PlayJA2GapSample(file.data(), RATE_11025, HIGHVOLUME, 1, MIDDLEPAN, &speech.gaps);
		if (speech.sound != SOUND_ERROR) return true;
		StopVoice();
	}
	return false;
}

// How long stock leaves words nobody speaks aloud (FindDelayForString; it does not count
// the two quote marks).
std::uint64_t ReadingTime(const CoopSpokenLine& line) noexcept
{
	const std::uint64_t letters = line.text.size();
	return (letters > 2 ? letters - 2 : 0) * LetterTime;
}

// Stock's "press a key to go on" option: the talk panel's words stay until the player acts.
bool WaitsForKey(const CoopSpokenLine& line) noexcept
{
	return line.kind == CoopLineKind::Panel && gGameSettings.fOptions[TOPTION_KEY_ADVANCE_SPEECH] != FALSE;
}

// InitFace's small picture: painted when the person is and there is such a picture.
std::string FaceFile(const CoopSession::CoopSpokenFace& face)
{
	TacticalPortraitSnapshot portrait;
	portrait.family = static_cast<TacticalPortraitFamily>(face.family);
	portrait.faceIndex = face.index;
	portrait.camouflage = static_cast<TacticalPortraitCamouflage>(face.camouflage);
	std::array<char, FullEngineCoopClientPortraitPathBytes> path{};
	if (!BuildFullEngineCoopClientPortraitAssetPath(portrait, false, path.data(), path.size())) return {};
	if (face.camouflage && !GraphicFileExists(path.data()))
		(void)BuildFullEngineCoopClientPortraitAssetPath(portrait, true, path.data(), path.size());
	return path.data();
}

void BeginLine(std::uint64_t now)
{
	Speech& speech = State();
	const CoopSpokenLine& line = speech.ear.talking();
	StopVoice();
	speech.began = now;
	speech.quiet = false;
	speech.quietSince = 0;
	speech.nextVoice = 0;
	speech.voiced = gGameSettings.fOptions[TOPTION_SPEECH] != FALSE && PlayNextVoice(line);
	speech.moves.start(now, line.face.blinkEvery, line.face.expressionEvery, Roll());
	speech.faceFile = FaceFile(line.face);
	if (line.kind != CoopLineKind::Panel) return;
	const bool same = speech.panel.number && speech.panel.speaker == line.speaker && speech.panel.face == line.face;
	speech.panel = line;
	if (!same || !speech.panelMoves.started())
		speech.panelMoves.start(now, line.face.blinkEvery, line.face.expressionEvery, Roll());
}

void FinishLine()
{
	Speech& speech = State();
	StopVoice();
	speech.ear.over();
	speech.quiet = false;
}

// Follows the voice, or the time the words need. True once the line is over.
bool LineRanOut(std::uint64_t now)
{
	Speech& speech = State();
	const CoopSpokenLine& line = speech.ear.talking();
	if (!speech.quiet)
	{
		bool through = false;
		if (speech.sound != NO_SAMPLE)
		{
			if (SoundIsPlaying(speech.sound) && now - speech.began < line.milliseconds + SoundTooLong)
				PollAudioGap(speech.sound, &speech.gaps);
			else
			{
				StopVoice();
				through = !PlayNextVoice(line);
			}
		}
		else through = now - speech.began >= ReadingTime(line);
		if (!through) return false;
		speech.quiet = true;
		speech.quietSince = now;
	}
	return now - speech.quietSince >= LineLingers && !WaitsForKey(line);
}

void ReadPages()
{
	Speech& speech = State();
	const auto* const headPage = CoopClientBookPage(CoopBookChapter::Speech, CoopSession::CoopSpeechHeadPage);
	CoopSession::CoopSpeechHead head;
	if (!headPage || !CoopSession::ReadCoopSpeechHead(headPage->bytes, head))
	{
		// The connection is gone: what is said now may be said to its end by nobody.
		if (speech.ear.talking().number) FinishLine();
		speech.ear.head(nullptr);
		speech.muted.clear();
		speech.endOrder = 0;
		speech.panel = {};
		return;
	}
	const bool talked = speech.ear.talking().number != 0;
	speech.ear.head(&head);
	if (talked && !speech.ear.talking().number) FinishLine();
	for (std::size_t i = 0; i < CoopSession::CoopSpeechLinePages; ++i)
	{
		const auto* const page = CoopClientBookPage(CoopBookChapter::Speech,
			static_cast<std::uint8_t>(CoopSession::CoopSpeechFirstLinePage + i));
		CoopSpokenLine line;
		if (page && !page->bytes.empty() && CoopSession::ReadCoopSpokenLine(page->bytes, line))
			(void)speech.ear.take(line, CoopClientTrades());
	}
	const auto* const muted = CoopClientBookPage(CoopBookChapter::Speech, CoopSession::CoopSpeechMutedPage);
	if (!muted || !CoopSession::ReadCoopMutedMercs(muted->bytes, speech.muted)) speech.muted.clear();
}

void TellServer()
{
	Speech& speech = State();
	if (!speech.endOrder || CoopClientBookOrderPending()) return;
	CoopSession::CoopBookWriter order;
	CoopSession::WriteCoopEndLine(speech.endOrder, order);
	(void)SendCoopClientBookOrder(CoopSession::CoopEndLineOrder, order);
	speech.endOrder = 0;
}

PIXEL Colour(int red, int green, int blue) { return Get16BPPColor(FROMRGB(red, green, blue)); }

// One part of a bar, in percent of its 42 pixels from `from` up: three columns wide, the
// outer two in the shadow's colour (Interface Utils.cpp).
void BarPart(std::int32_t x, std::int32_t bottom, int from, int percent, PIXEL shadow, PIXEL colour)
{
	if (percent <= 0) return;
	const std::int32_t low = bottom - from * 42 / 100, high = bottom - (from + percent) * 42 / 100;
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x, high, x + 1, low + 1, shadow);
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x + 1, high, x + 2, low + 1, colour);
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x + 2, high, x + 3, low + 1, shadow);
}

// DrawLifeUIBarEx, DrawBreathUIBarEx and DrawMoraleUIBarEx from the line's own numbers.
// The breath bar of the merc who acts now stands on gold, everybody else's on brown.
void DrawBars(const CoopSpokenLine& line, std::int32_t boxX, std::int32_t boxY, bool acting)
{
	if (!line.life) return;
	const std::int32_t bottom = boxY + 47;
	BarPart(boxX + 69, bottom, 0, line.life, Colour(108, 12, 12), Colour(200, 0, 0));
	const int bandaged = line.lifeMax - line.life - line.bleeding;
	BarPart(boxX + 69, bottom, line.life, bandaged, Colour(156, 60, 60), Colour(222, 132, 132));
	BarPart(boxX + 69, bottom, line.life + (std::max)(bandaged, 0), line.bleeding, Colour(128, 128, 60), Colour(240, 240, 20));
	Speech& speech = State();
	if (speech.bars.load("INTERFACE\\Bars.sti"))
		BltVideoObjectFromIndex(FRAME_BUFFER, speech.bars.id, acting ? 1 : 0, boxX + 75, bottom - 42, VO_BLT_SRCTRANSPARENCY, nullptr);
	if (line.breathMax <= 97)
		BarPart(boxX + 75, bottom, 0, line.breathMax + 3, Colour(1, 1, 1), Colour(1, 1, 1));
	BarPart(boxX + 75, bottom, 0, line.breathMax, Colour(0, 0, 0), Colour(0, 0, 0));
	BarPart(boxX + 75, bottom, 0, line.breath, Colour(17, 24, 170), Colour(46, 51, 243));
	BarPart(boxX + 81, bottom, 0, line.morale, Colour(8, 112, 12), Colour(8, 180, 12));
}

void DrawCentred(std::int32_t x, std::int32_t y, const std::wstring& text, INT16 mostPixels)
{
	std::array<CHAR16, CoopSession::MaximumCoopSpokenPlace + 8> words{};
	const std::size_t length = (std::min)(text.size(), words.size() - 6);
	std::copy(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(length), words.begin());
	if (mostPixels) ReduceStringLength(words.data(), words.size(), mostPixels, BLOCKFONT2);
	INT16 textX = 0, textY = 0;
	VarFindFontCenterCoordinates(static_cast<INT16>(x), static_cast<INT16>(y), 73, 9, BLOCKFONT2, &textX, &textY,
		L"%ls", words.data());
	mprintf(textX, textY, L"%ls", words.data());
}

// RenderFaceOverlay.
Rect DrawFaceBox(const CoopSpokenLine& line, std::int32_t x, std::int32_t y, std::uint64_t now, bool acting)
{
	Speech& speech = State();
	Picture& frame = line.here ? speech.frameWithBars : speech.frame;
	if (!frame.load(line.here ? "INTERFACE\\communicationpopup.sti" : "INTERFACE\\communicationpopup_2.sti")) return {};
	BltVideoObjectFromIndex(FRAME_BUFFER, frame.id, 0, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
	SetFont(BLOCKFONT2);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(FONT_MCOLOR_LTGRAY);
	SetFontShadow(DEFAULT_SHADOW);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	DrawCentred(x + (line.here ? 12 : 9), y + 55, line.name, 0);
	if (line.here && !line.place.empty()) DrawCentred(x + 12, y + 68, line.place, 64);
	if (line.here) DrawBars(line, x, y, acting);
	const auto frames = speech.moves.step(now, !speech.quiet, speech.gaps.audio_gap_active != FALSE, Roll());
	if (!speech.faceFile.empty() && speech.face.load(speech.faceFile))
	{
		const HVOBJECT picture = speech.face.get();
		const std::int32_t faceX = x + FaceInBoxX, faceY = y + FaceInBoxY;
		if (picture)
		{
			ColorFillVideoSurfaceArea(FRAME_BUFFER, faceX, faceY, faceX + picture->pETRLEObject[0].usWidth,
				faceY + picture->pETRLEObject[0].usHeight, 0);
			BltVideoObjectFromIndex(FRAME_BUFFER, speech.face.id, 0, faceX, faceY, VO_BLT_SRCTRANSPARENCY, nullptr);
			// The dying and the dead do not move their faces.
			if (picture->usNumberOfObjects >= CoopClientFaceMoves::PictureFrames && (!line.here || line.life >= 15))
			{
				const auto& at = line.face.smallSpots;
				if (frames.eyes) BltVideoObjectFromIndex(FRAME_BUFFER, speech.face.id, frames.eyes,
					faceX + at.eyesX, faceY + at.eyesY, VO_BLT_SRCTRANSPARENCY, nullptr);
				if (frames.mouth) BltVideoObjectFromIndex(FRAME_BUFFER, speech.face.id, frames.mouth,
					faceX + at.mouthX, faceY + at.mouthY, VO_BLT_SRCTRANSPARENCY, nullptr);
			}
		}
	}
	return {x, y, FaceBoxWidth, FaceBoxHeight};
}

// BeginCivQuote's place: centred on the person's top left corner when the box went up,
// kept inside the view. It does not follow them.
void PlaceBox(const CoopSpokenLine& box)
{
	Speech& speech = State();
	std::int32_t x = SCREEN_WIDTH / 2, y = SCREEN_HEIGHT / 2;
	FullEngineCoopClientActorScreenBox body;
	std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
	TalkPanelPoint tile;
	if (box.speaker.valid() && ProjectFullEngineCoopClientPresentationActor(box.speaker, body, name))
	{
		x = body.left;
		y = body.top;
	}
	else if (FullEngineCoopClientTalkPanel::anchorAt(box.grid, tile))
	{
		x = tile.x;
		y = tile.y - 60 - (box.level > 0 ? 50 : 0);
	}
	// Excerpts of a talk that distracts somebody (CheckChatPartners) show only over
	// people in the view; every other box is moved to its edge.
	speech.boxOutOfView = box.raise == CoopSession::CoopChatBoxRaise &&
		(x < gsVIEWPORT_START_X || x > gsVIEWPORT_END_X || y < gsVIEWPORT_WINDOW_START_Y || y > gsVIEWPORT_WINDOW_END_Y);
	x -= speech.boxWords.width / 2;
	y -= box.raise + speech.boxWords.height / 2;
	x = (std::max)(0, (std::min)(x, static_cast<std::int32_t>(SCREEN_WIDTH) - speech.boxWords.width));
	y = (std::max)(y, static_cast<std::int32_t>(gsVIEWPORT_WINDOW_START_Y));
	y = (std::min)(y, static_cast<std::int32_t>(SCREEN_HEIGHT) - INV_INTERFACE_HEIGHT - speech.boxWords.height);
	speech.boxX = x;
	speech.boxY = y;
	speech.boxPlaced = true;
}

void Render(bool map, TacticalEntityId acting)
{
	Speech& speech = State();
	const Rect faceBefore = speech.faceAt, wordsBefore = speech.wordsAt, boxBefore = speech.boxAt;
	speech.faceAt = speech.wordsAt = speech.boxAt = {};
	const CoopSpokenLine& line = speech.ear.talking();
	const std::uint64_t now = Now();
	// The talk panel and the shop have the speaker's face and words themselves.
	const bool ownBoxes = line.number && line.kind != CoopLineKind::Panel && line.kind != CoopLineKind::Shop;
	if (ownBoxes)
	{
		// On the map a person who is not here stands where the server's story puts them;
		// everybody else sits in stock's corner.
		const bool outside = line.kind == CoopLineKind::Outside;
		const std::int32_t left = map || outside ? xResOffset : 0, top = map ? yResOffset : 0;
		const std::int32_t faceX = map && outside ? line.mapX + left : FaceBoxX + left;
		const std::int32_t faceY = map && outside ? line.mapY + top : SpeechBoxY + top;
		const std::int32_t wordsX = map && outside ? faceX + MapTextBesideFace : TextBoxX + left;
		if (gGameSettings.fOptions[TOPTION_SPEECH])
			speech.faceAt = DrawFaceBox(line, faceX, faceY, now, acting.valid() && line.speaker == acting);
		if ((gGameSettings.fOptions[TOPTION_SUBTITLES] || !speech.voiced) && speech.words.prepare(line.text))
			speech.wordsAt = speech.words.draw(wordsX, faceY);
	}
	if (!speech.wordsAt.width) speech.words.release();
	const CoopSpokenLine& box = speech.ear.box();
	if (box.number && !map && !(speech.boxPlaced && speech.boxOutOfView) && speech.boxWords.prepare(box.text))
	{
		if (!speech.boxPlaced) PlaceBox(box);
		if (!speech.boxOutOfView) speech.boxAt = speech.boxWords.draw(speech.boxX, speech.boxY);
	}
	if (!speech.boxAt.width) speech.boxWords.release();
	// What a box that went away or changed leaves behind goes with the next whole picture.
	const auto left = [](const Rect& before, const Rect& after) { return before.width && !(before == after); };
	if (!map && (left(faceBefore, speech.faceAt) || left(wordsBefore, speech.wordsAt) || left(boxBefore, speech.boxAt)))
		SetRenderFlags(RENDER_FLAG_FULL);
	SetFont(FONT12ARIAL);
	SetFontShadow(DEFAULT_SHADOW);
}

// 1 = the line's boxes, 2 = the box over somebody, 0 = neither.
int BoxAt(std::int32_t x, std::int32_t y)
{
	const Speech& speech = State();
	if (speech.boxAt.contains(x, y)) return 2;
	return speech.faceAt.contains(x, y) || speech.wordsAt.contains(x, y) ? 1 : 0;
}
}

void ServeCoopClientSpeech() noexcept
{
	try
	{
		Speech& speech = State();
		const std::uint64_t now = Now(), changes = CoopClientBookChanges(CoopBookChapter::Speech);
		if (changes != speech.seen)
		{
			speech.seen = changes;
			ReadPages();
		}
		if (speech.ear.talking().number && (speech.ear.cutShort() || LineRanOut(now))) FinishLine();
		if (!speech.ear.talking().number && speech.ear.next()) BeginLine(now);
		const CoopSpokenLine& box = speech.ear.box();
		if (box.number != speech.boxNumber)
		{
			speech.boxNumber = box.number;
			speech.boxBegan = now;
			speech.boxPlaced = false;
		}
		else if (box.number && now - speech.boxBegan > box.milliseconds) speech.ear.boxGone();
		TellServer();
	}
	catch (...) {}
}

void RenderCoopClientSpeech(bool map, TacticalEntityId acting) noexcept
{
	try { Render(map, acting); }
	catch (...) {}
}

bool EndCoopClientLine() noexcept
{
	try
	{
		Speech& speech = State();
		const std::uint32_t number = speech.ear.talking().number;
		if (!number) return false;
		if (Now() - speech.began < LineStays) return true;
		// Of a line of its own the client tells nobody.
		if (number != CoopSession::CoopOwnLine) speech.endOrder = number;
		FinishLine();
		return true;
	}
	catch (...) { return false; }
}

bool SayCoopClientLine(CoopSpokenLine line) noexcept
{
	try
	{
		line.milliseconds = static_cast<std::uint32_t>((std::min)((std::max)(ReadingTime(line), std::uint64_t{1}),
			std::uint64_t{CoopSession::MaximumCoopSpokenMilliseconds}));
		return State().ear.tell(std::move(line));
	}
	catch (...) { return false; }
}

bool EndCoopClientBox(bool force) noexcept
{
	Speech& speech = State();
	if (!speech.ear.box().number) return false;
	if (force || Now() - speech.boxBegan >= BoxStays) speech.ear.boxGone();
	return true;
}

bool CoopClientBoxTalks() noexcept
{
	return State().ear.box().number != 0;
}

bool HandleCoopClientSpeechInput(const InputAtom& event, bool escape) noexcept
{
	try
	{
		Speech& speech = State();
		const CoopSpokenLine& line = speech.ear.talking();
		const std::int32_t x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
		// Stock's "any key goes on".
		if (line.number && speech.quiet && WaitsForKey(line) &&
			(event.usEvent == KEY_UP || event.usEvent == LEFT_BUTTON_UP)) return EndCoopClientLine();
		switch (event.usEvent)
		{
			case KEY_DOWN:
				if (!line.number || (event.usParam != BACKSPACE && (event.usParam != ESC || !escape))) return false;
				speech.keyHeld = event.usParam;
				return EndCoopClientLine();
			case KEY_REPEAT:
				return speech.keyHeld && event.usParam == speech.keyHeld;
			case KEY_UP:
				// The release belongs to the press that ended the line.
				if (!speech.keyHeld || event.usParam != speech.keyHeld) return false;
				speech.keyHeld = 0;
				return true;
			case LEFT_BUTTON_DOWN:
				speech.pressed = BoxAt(x, y);
				return speech.pressed != 0;
			case LEFT_BUTTON_UP:
			{
				const int pressed = speech.pressed, over = BoxAt(x, y);
				speech.pressed = 0;
				if (pressed && pressed == over) (void)(over == 1 ? EndCoopClientLine() : EndCoopClientBox());
				return pressed || over;
			}
			case RIGHT_BUTTON_DOWN:
			case RIGHT_BUTTON_UP:
				return BoxAt(x, y) != 0;
			default: return false;
		}
	}
	catch (...) { return false; }
}

bool OverCoopClientSpeech(std::int32_t x, std::int32_t y) noexcept
{
	return BoxAt(x, y) != 0;
}

std::size_t CoopClientSpeechBoxes(SGPRect (&places)[CoopClientSpeechPlaces]) noexcept
{
	const Speech& speech = State();
	std::size_t count = 0;
	for (const Rect* const box : {&speech.faceAt, &speech.wordsAt, &speech.boxAt})
	{
		if (box->width <= 0 || box->height <= 0) continue;
		SGPRect& place = places[count++];
		place.iLeft = box->x;
		place.iTop = box->y;
		place.iRight = box->x + box->width;
		place.iBottom = box->y + box->height;
	}
	return count;
}

bool CoopClientPanelTalks() noexcept
{
	return State().ear.panelTalks();
}

CoopClientPanelSpeech CoopClientPanelLine() noexcept
{
	CoopClientPanelSpeech panel;
	try
	{
		Speech& speech = State();
		const CoopSpokenLine& line = speech.ear.talking();
		const bool now = line.number && line.kind == CoopLineKind::Panel;
		panel.talking = speech.ear.panelTalks();
		if (now && (gGameSettings.fOptions[TOPTION_SUBTITLES] || !speech.voiced)) panel.text = line.text.c_str();
		if (!speech.panel.number) return panel;
		panel.face = speech.panel.face;
		panel.speaker = speech.panel.speaker;
		panel.frames = speech.panelMoves.step(Now(), now && !speech.quiet, speech.gaps.audio_gap_active != FALSE, Roll());
	}
	catch (...) {}
	return panel;
}

CoopClientShopSpeech CoopClientShopLine() noexcept
{
	const Speech& speech = State();
	const CoopSpokenLine& line = speech.ear.talking();
	CoopClientShopSpeech shop;
	shop.talking = line.number && line.kind == CoopLineKind::Shop;
	if (!shop.talking) return shop;
	shop.talks = !speech.quiet;
	shop.pauses = speech.gaps.audio_gap_active != FALSE;
	if (gGameSettings.fOptions[TOPTION_SUBTITLES] || !speech.voiced) shop.text = line.text.c_str();
	return shop;
}

bool CoopClientMercMuted(TacticalEntityId merc) noexcept
{
	const auto& muted = State().muted;
	return std::find(muted.begin(), muted.end(), merc) != muted.end();
}

bool SendCoopClientMercMute(TacticalEntityId merc, bool mute) noexcept
{
	try
	{
		CoopSession::CoopBookWriter order;
		CoopSession::WriteCoopMuteMerc(merc, mute, order);
		return SendCoopClientBookOrder(CoopSession::CoopMuteMercOrder, order);
	}
	catch (...) { return false; }
}

bool SendCoopClientTalkToTeammate(TacticalEntityId merc, TacticalEntityId teammate) noexcept
{
	try
	{
		CoopSession::CoopBookWriter order;
		CoopSession::WriteCoopTalkToTeammate(merc, teammate, order);
		return SendCoopClientBookOrder(CoopSession::CoopTalkToTeammateOrder, order);
	}
	catch (...) { return false; }
}

bool TakeCoopClientSpeechAnswer(const CoopSession::CoopBookAnswer& answer)
{
	return answer.kind == CoopSession::CoopEndLineOrder;
}

CoopClientSpeechView CaptureCoopClientSpeech() noexcept
{
	const Speech& speech = State();
	CoopClientSpeechView view;
	view.line = speech.ear.talking().number;
	view.box = speech.ear.box().number;
	view.voice = speech.sound != NO_SAMPLE;
	view.faceShown = speech.faceAt.width != 0;
	view.textShown = speech.wordsAt.width != 0;
	view.boxShown = speech.boxAt.width != 0;
	view.waiting = speech.ear.waiting();
	return view;
}
