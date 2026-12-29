#include "CoopClientScenes.h"

#include "CoopClientBook.h"
#include "CoopClientFaceMoves.h"
#include "CoopClientSceneStage.h"
#include "CoopClientSpeech.h"
#include "FullEngineCoopClientMapBoxes.h"
#include "FullEngineCoopClientPresentationPortraits.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientRuntime.h"
#include "FullEngineCoopClientTalkPanel.h"

#include "Cinematics Bink.h"
#include "Cinematics.h"
#include "Credits.h"
#include "Dialogue Control.h"
#include "Encrypted File.h"
#include "english.h"
#include "FileMan.h"
#include "Font Control.h"
#include "GameSettings.h"
#include "GAP.H"
#include "INIReader.h"
#include "Interface.h"
#include "input.h"
#include "Items.h"
#include "local.h"
#include "MercTextBox.h"
#include "Music Control.h"
#include "Render Dirty.h"
#include "renderworld.h"
#include "screenids.h"
#include "Sound Control.h"
#include "soundman.h"
#include "Timer Control.h"
#include "Utilities.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "Weapons.h"
#include "WordWrap.h"

#include <Multiplayer/CoopScenePlayer.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace
{
using namespace CoopSession;

constexpr std::uint64_t FadeTime = 500;
// One quote in stock's .EDT files, in bytes of two a letter (Dialogue Control.cpp).
constexpr UINT32 QuoteBytes = 480;
// InternalShutupaYoFace: nobody clicks a line away faster.
constexpr std::uint64_t LineStays = 500;
constexpr std::uint64_t LineLingers = 300, LetterTime = 60, ShortestLine = 1500;
// A sound that never ends must not hold up the scene.
constexpr std::uint64_t LongestVoice = 60000;
// The connection may be gone for a moment; longer, and the other player skipped it.
constexpr std::uint64_t PageMayBeGone = 2500;
constexpr std::uint64_t TellAgain = 5000;
// What the pages already say when a player comes in has been before their time.
constexpr std::uint64_t ComingIn = 3000;
constexpr std::uint64_t BoxWaits = 1500;
// A helicopter waits so long for the sector to be on the screen.
constexpr std::uint64_t LandingWaits = 60000;
// Stock's SexScreenHandle.
constexpr std::uint64_t SmileStep = 100, SmileEnd = 1000;
constexpr int SmileSteps = 32, SmileStill = 24, SmilePictures = 8;
// Somebody in the sector may still be speaking: the scene lets them finish, but not for ever.
constexpr std::uint64_t LineFinishes = 10000;

std::uint64_t Now() noexcept { return FullEngineCoopClientMessageClock(); }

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

// Everybody's words and voices: stock's panel for the people of the country, the talking
// face in the corner for the mercs.
class Speaker
{
	std::minstd_rand dice_{std::random_device{}()};
	auto roll() { return [this](std::uint32_t below) { return static_cast<std::uint32_t>(dice_() % below); }; }

public:
	void open(const CoopScene* scene) { scene_ = scene; }

	bool say(std::uint8_t person, std::uint16_t quote, std::uint64_t now)
	{
		stop();
		if (!scene_ || person >= scene_->people.size()) return false;
		const CoopScenePerson& who = scene_->people[person];
		const bool merc = who.files == CoopSceneVoice::Merc;
		std::array<CHAR8, 128> file{};
		std::array<CHAR16, QuoteBytes / 2 + 1> words{};
		std::snprintf(file.data(), file.size(), merc ? "MERCEDT\\%03u.EDT" : "NPCDATA\\%03u.EDT", unsigned(who.voice));
		if (!FileExists(file.data()) || !LoadEncryptedDataFromFile(file.data(), words.data(), UINT32(quote) * QuoteBytes, QuoteBytes))
			words[0] = L'\0';
		words.back() = L'\0';
		voiced_ = play(who.voice, quote, merc);
		if (!words[0] && !voiced_) return false;
		words_.clear();
		if (words[0] && (!voiced_ || gGameSettings.fOptions[TOPTION_SUBTITLES])) words_ = std::wstring(L"\"") + words.data() + L"\"";
		letters_ = std::wcslen(words.data());
		if (person != person_ || !panel_)
		{
			anchored_ = false;
			person_ = person;
			moves_ = {};
		}
		if (!moves_.started()) moves_.start(now, who.face.blinkEvery, who.face.expressionEvery, roll());
		panel_ = !merc;
		speaking_ = true;
		quiet_ = next_ = false;
		began_ = now;
		return true;
	}

	// True while the line still goes on.
	bool talking(std::uint64_t now)
	{
		if (!speaking_) return false;
		if (next_ && now - began_ >= LineStays) { stop(); return false; }
		if (!quiet_)
		{
			if (sound_ != NO_SAMPLE && SoundIsPlaying(sound_) && now - began_ < LongestVoice)
			{
				PollAudioGap(sound_, &gaps_);
				return true;
			}
			if (!voiced_ && now - began_ < (std::max)(ShortestLine, letters_ * LetterTime)) return true;
			silence();
			quiet_ = true;
			quietSince_ = now;
		}
		// Stock's option to go on with a key only.
		if (panel_ && gGameSettings.fOptions[TOPTION_KEY_ADVANCE_SPEECH]) return true;
		if (now - quietSince_ < LineLingers) return true;
		stop();
		return false;
	}
	void next() noexcept { next_ = true; }
	void stop() noexcept
	{
		silence();
		speaking_ = quiet_ = next_ = false;
	}
	void closePanel() noexcept { panel_ = false; }

	void draw(const CoopClientSceneWords& words, const CoopScenePlayer& player, std::uint64_t now)
	{
		const bool corner = speaking_ && !panel_;
		if (!corner && box_ != -1) releaseBox();
		if (!scene_ || person_ >= scene_->people.size() || (!panel_ && !corner)) { talk_.render(nullptr); return; }
		const CoopScenePerson& who = scene_->people[person_];
		const CoopClientFaceMoves::Frames frames = moves_.step(now, speaking_ && !quiet_, gaps_.audio_gap_active != FALSE, roll());
		if (corner)
		{
			talk_.render(nullptr);
			drawCorner(who, frames);
			return;
		}
		FullEngineCoopClientTalkPanelView view;
		if (!anchored_)
		{
			const std::int32_t grid = player.pose(person_).grid >= 0 ? player.pose(person_).grid : scene_->camera;
			if (!FullEngineCoopClientTalkPanel::anchorAt(grid, anchor_)) anchor_ = {SCREEN_WIDTH / 2, SCREEN_HEIGHT / 3};
			anchored_ = true;
		}
		view.anchor = anchor_;
		view.name = who.name.c_str();
		for (std::size_t i = 0; i < view.words.size() && i < words.talk.size(); ++i) view.words[i] = words.talk[i] ? words.talk[i] : L"";
		view.done = words.done ? words.done : L"";
		view.quote = words_.c_str();
		view.speaking = speaking_;
		view.state = TalkPanelStateFor(false, speaking_, false);
		view.face = Portrait(who);
		view.variant = player.pose(person_).shot && who.shotVariant ? who.shotVariant : who.face.variant;
		view.spots = who.face.bigSpots;
		view.frames = frames;
		talk_.render(&view);
	}

	void close() noexcept
	{
		stop();
		talk_.render(nullptr);
		releaseBox();
		frame_.release();
		face_.release();
		scene_ = nullptr;
		panel_ = anchored_ = false;
		person_ = CoopSceneNobody;
	}

private:
	static TacticalPortraitSnapshot Portrait(const CoopScenePerson& who) noexcept
	{
		TacticalPortraitSnapshot portrait;
		portrait.family = static_cast<TacticalPortraitFamily>(who.face.family);
		portrait.faceIndex = who.face.index;
		portrait.camouflage = static_cast<TacticalPortraitCamouflage>(who.face.camouflage);
		return portrait;
	}

	bool play(unsigned voice, unsigned quote, bool merc)
	{
		if (!gGameSettings.fOptions[TOPTION_SPEECH]) return false;
		std::array<CHAR8, 128> stem{}, file{};
		std::snprintf(stem.data(), stem.size(), merc ? "SPEECH\\%03u_%03u" : "NPC_SPEECH\\%03u_%03u", voice, quote);
		if (!SoundFileExists(stem.data(), file.data(), file.size())) return false;
		sound_ = PlayJA2GapSample(file.data(), RATE_11025, HIGHVOLUME, 1, MIDDLEPAN, &gaps_);
		if (sound_ != SOUND_ERROR) return true;
		silence();
		return false;
	}
	void silence() noexcept
	{
		if (sound_ != NO_SAMPLE && sound_ != SOUND_ERROR && SoundIsPlaying(sound_)) SoundStop(sound_);
		if (gaps_.pHead) AudioGapListDone(&gaps_);
		gaps_ = {};
		sound_ = NO_SAMPLE;
	}
	void releaseBox() noexcept
	{
		if (box_ != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(box_));
		box_ = -1;
		boxWords_.clear();
	}

	// RenderFaceOverlay for somebody who is not in the sector, and the words beside it.
	void drawCorner(const CoopScenePerson& who, const CoopClientFaceMoves::Frames& frames)
	{
		constexpr std::int32_t X = 10, Y = 20, FaceX = X + 14, FaceY = Y + 6, WordsX = 110;
		if (frame_.load("INTERFACE\\communicationpopup_2.sti"))
			BltVideoObjectFromIndex(FRAME_BUFFER, frame_.id, 0, X, Y, VO_BLT_SRCTRANSPARENCY, nullptr);
		std::array<char, FullEngineCoopClientPortraitPathBytes> path{};
		if (BuildFullEngineCoopClientPortraitAssetPath(Portrait(who), false, path.data(), path.size()) && face_.load(path.data()))
			if (const HVOBJECT picture = face_.get())
			{
				ColorFillVideoSurfaceArea(FRAME_BUFFER, FaceX, FaceY, FaceX + picture->pETRLEObject[0].usWidth,
					FaceY + picture->pETRLEObject[0].usHeight, 0);
				BltVideoObjectFromIndex(FRAME_BUFFER, face_.id, 0, FaceX, FaceY, VO_BLT_SRCTRANSPARENCY, nullptr);
				if (picture->usNumberOfObjects >= CoopClientFaceMoves::PictureFrames)
				{
					const CoopFaceSpots& at = who.face.smallSpots;
					if (frames.eyes) BltVideoObjectFromIndex(FRAME_BUFFER, face_.id, frames.eyes,
						FaceX + at.eyesX, FaceY + at.eyesY, VO_BLT_SRCTRANSPARENCY, nullptr);
					if (frames.mouth) BltVideoObjectFromIndex(FRAME_BUFFER, face_.id, frames.mouth,
						FaceX + at.mouthX, FaceY + at.mouthY, VO_BLT_SRCTRANSPARENCY, nullptr);
				}
			}
		SetFont(BLOCKFONT2);
		SetFontBackground(FONT_MCOLOR_BLACK);
		SetFontForeground(FONT_MCOLOR_LTGRAY);
		SetFontShadow(DEFAULT_SHADOW);
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		INT16 nameX = 0, nameY = 0;
		VarFindFontCenterCoordinates(X + 9, Y + 55, 73, 9, BLOCKFONT2, &nameX, &nameY, L"%ls", who.name.c_str());
		mprintf(nameX, nameY, L"%ls", who.name.c_str());
		if (words_.empty()) { releaseBox(); return; }
		if (box_ == -1 || boxWords_ != words_)
		{
			releaseBox();
			std::vector<CHAR16> text(words_.begin(), words_.end());
			text.push_back(L'\0');
			UINT16 width = 0, height = 0;
			box_ = PrepareMercPopupBox(-1, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, text.data(), 200, 0, 0, 0, &width, &height);
			boxWords_ = words_;
		}
		if (box_ != -1 && !RenderMercPopUpBoxFromIndex(box_, WordsX, Y, FRAME_BUFFER)) { box_ = -1; boxWords_.clear(); }
	}

	const CoopScene* scene_ = nullptr;
	std::uint8_t person_ = CoopSceneNobody;
	bool speaking_ = false, voiced_ = false, quiet_ = false, next_ = false, panel_ = false, anchored_ = false;
	std::uint64_t began_ = 0, quietSince_ = 0, letters_ = 0;
	std::wstring words_, boxWords_;
	UINT32 sound_ = NO_SAMPLE;
	AudioGapList gaps_{};
	TalkPanelPoint anchor_{};
	FullEngineCoopClientTalkPanel talk_;
	INT32 box_ = -1;
	Picture frame_, face_;
	CoopClientFaceMoves moves_;
};

enum class Mode : std::uint8_t { None, Room, Film, Credits, Smile };

struct Show final : CoopSceneStageHost
{
	CoopClientSceneWords words;
	std::uint64_t now = 0;
	// The pages.
	std::uint64_t changes = UINT64_MAX;
	bool havePage = false;
	CoopScene page;
	std::uint64_t pageAt = 0;
	std::uint64_t connectedAt = 0;
	std::uint64_t pictures = 0, bells = 0, bellWorld = 0;
	bool smileDue = false;
	CoopLanding landing;
	std::uint64_t landingAt = 0;
	bool landingDue = false;

	Mode mode = Mode::None;
	// What plays, as it stood on the page last.
	CoopScene scene;
	std::unique_ptr<CoopClientSceneStage> stage;
	std::unique_ptr<CoopScenePlayer> player;
	Speaker speaker;
	std::uint64_t began = 0, leaving = 0;
	// What this player is through with, and what this machine cannot show.
	std::uint64_t finished = 0, broken = 0, toldAt = 0;
	UINT8 musicBefore = MUSIC_NONE;
	// The scene that waits for somebody's last words, and since when.
	std::uint64_t dueFor = 0, dueSince = 0;

	// The queen's question.
	FullEngineCoopClientMapMessage question;
	std::int32_t pressed = -1;
	std::uint64_t answeredAt = 0;
	std::uint16_t answeredBeat = 0;
	std::wstring note;
	std::uint64_t noteAt = 0;

	std::vector<std::string> films;
	std::size_t film = 0;
	SMKFLIC* smacker = nullptr;
	BINKFLIC* bink = nullptr;
	bool playersReady = false;

	Picture smile;
	int smileStep = 0;
	std::uint64_t smileAt = 0;

	std::uint64_t boxFor = 0, boxSince = 0;

	CoopSceneMotion motion(std::uint8_t person, CoopSceneMove move) override
	{
		return stage ? stage->motion(person, move) : CoopSceneMotion{};
	}
	std::vector<std::int32_t> route(std::int32_t from, std::int32_t to, const std::vector<std::int32_t>& taken) override
	{
		return stage ? stage->route(from, to, taken) : std::vector<std::int32_t>{};
	}
	bool say(std::uint8_t person, std::uint16_t quote) override { return speaker.say(person, quote, now); }
	bool talking() override { return speaker.talking(now); }
	void closePanel() override { speaker.closePanel(); }
	void sound(CoopSceneSound heard) override
	{
		if (heard == CoopSceneSound::Slap) (void)PlayJA2Sample(SLAP_2, RATE_11025, HIGHVOLUME, 1, MIDDLEPAN);
		else if (heard == CoopSceneSound::Punch) (void)PlayJA2Sample(SWOOSH_3, RATE_11025, HIGHVOLUME, 1, MIDDLEPAN);
		else if (Weapon[DESERTEAGLE].sSound) (void)PlayJA2Sample(Weapon[DESERTEAGLE].sSound, RATE_11025, HIGHVOLUME, 1, MIDDLEPAN);
	}
};

Show& State()
{
	static Show show;
	return show;
}

void SendNumber(std::uint16_t kind, std::uint64_t number)
{
	CoopBookWriter order;
	WriteCoopSceneNumber(order, number);
	(void)SendCoopClientBookOrder(kind, order);
}

template <class Value, class Read>
bool ReadPage(std::uint8_t number, Value& value, Read read)
{
	const CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::Scenes, number);
	if (!page || page->bytes.empty()) return false;
	CoopBookReader reader(page->bytes);
	return read(reader, value);
}

void ReadPages(Show& show)
{
	CoopCampaignStatus status;
	bool leader = false;
	if (!GetFullEngineCoopClientRuntime().campaignStatus(status, leader)) show.connectedAt = 0;
	else if (!show.connectedAt) show.connectedAt = show.now;
	const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::Scenes);
	if (changes == show.changes) return;
	show.changes = changes;
	show.havePage = ReadPage(CoopScenePage, show.page, ReadCoopScene);
	const bool old = !show.connectedAt || show.now - show.connectedAt < ComingIn;
	CoopLanding landing;
	if (ReadPage(CoopLandingPage, landing, ReadCoopLanding))
	{
		if (landing.number != show.landing.number) { show.landingDue = !old; show.landingAt = show.now; }
		show.landing = std::move(landing);
	}
	CoopPicture picture;
	if (ReadPage(CoopPicturePage, picture, ReadCoopPicture) && picture.number != show.pictures)
	{
		show.smileDue = !old;
		show.pictures = picture.number;
	}
	CoopBoxing match;
	if (ReadPage(CoopBoxingPage, match, ReadCoopBoxing) && (match.bells != show.bells || match.worldGeneration != show.bellWorld))
	{
		// Stock's NPC_ACTION_START_BOXING_MATCH.
		if (!old && match.bells && (match.worldGeneration != show.bellWorld || match.bells > show.bells))
			(void)PlayJA2Sample(BOXING_BELL, RATE_11025, MIDVOLUME, 5, MIDDLEPAN);
		show.bells = match.bells;
		show.bellWorld = match.worldGeneration;
	}
}

void TellServer(Show& show)
{
	if (!show.havePage || show.page.number != show.finished || show.page.stage != CoopSceneStage::Playing ||
		CoopClientBookOrderPending() || (show.toldAt && show.now - show.toldAt < TellAgain)) return;
	SendNumber(CoopSceneSeenOrder, show.finished);
	show.toldAt = show.now;
}

bool RoomDue(const Show& show) noexcept
{
	return show.havePage && show.page.stage == CoopSceneStage::Playing && show.page.number != show.finished &&
		show.page.number != show.broken;
}

// Two voices at once would be a muddle: whoever still speaks here ends the line first.
bool SomebodySpeaks(Show& show) noexcept
{
	if (show.dueFor != show.page.number) { show.dueFor = show.page.number; show.dueSince = show.now; }
	const CoopClientSpeechView speech = CaptureCoopClientSpeech();
	if (!speech.line && !speech.waiting) return false;
	if (show.now - show.dueSince < LineFinishes) return true;
	(void)EndCoopClientLine();
	return false;
}

// A Meanwhile is told in its box then; for the ending there is only the server to tell.
void CannotShow(Show& show) noexcept
{
	if (show.scene.kind == CoopSceneKind::Meanwhile) { show.broken = show.scene.number; return; }
	show.finished = show.scene.number;
	show.toldAt = 0;
}

// CoopClientAtmosphere.cpp keeps the song going, and chooses its own again afterwards.
void BeginMusic(Show& show)
{
	show.musicBefore = GetMusicMode();
	(void)SetMusicMode(MUSIC_MAIN_MENU);
}

void CloseRoom(Show& show) noexcept
{
	show.speaker.close();
	show.question.render(nullptr);
	show.pressed = -1;
	show.player.reset();
	show.stage.reset();
	show.leaving = 0;
	show.note.clear();
	SetFrameFadeAlpha(0);
}

// Back to the co-op screens, which draw everything again.
void Finish(Show& show) noexcept
{
	show.finished = show.scene.number;
	show.toldAt = 0;
	show.mode = Mode::None;
	(void)SetMusicMode(show.musicBefore);
	SetRenderFlags(RENDER_FLAG_FULL);
	InvalidateScreen();
	std::fprintf(stderr, "[co-op client] scene over: number=%llu\n", static_cast<unsigned long long>(show.scene.number));
}

void BeginFilm(Show& show)
{
	show.mode = Mode::Film;
	show.films.clear();
	show.film = 0;
	// Without a screen there is nothing to film for, and the player of old films spins there.
	const char* const driver = std::getenv("SDL_VIDEODRIVER");
	if (driver && (!std::strcmp(driver, "dummy") || !std::strcmp(driver, "offscreen"))) return;
	// Stock's IntroScreenInit.
	CIniReader ini("IntroVideos.ini");
	const bool none = ini.ReadBoolean("INTRO", "NO_DEFAULT_VALUES", false) != false;
	const auto name = [&](const char* key, const char* usual) {
		const STR8 found = ini.ReadString("INTRO_ENDING", key, none ? "" : usual);
		if (found && *found) show.films.push_back(found);
	};
	if (show.scene.miguelDead) name("INTRO_END_END_SPEECH_NO_MIGUEL", "INTRO\\Throne_NoMig");
	else name("INTRO_END_END_SPEECH_MIGUEL", "INTRO\\Throne_Mig");
	name("INTRO_END_HELI_FLYBY", "INTRO\\Heli_FlyBy");
	if (show.scene.skyriderDead) name("INTRO_END_NOSKYRIDER_HELICOPTER", "INTRO\\Heli_NoSky");
	else name("INTRO_END_SKYRIDER_HELICOPTER", "INTRO\\Heli_Sky");
	(void)SetMusicMode(MUSIC_NONE);
}

void CloseFilm(Show& show) noexcept
{
	if (show.smacker) SmkCloseFlic(show.smacker);
	if (show.bink) BinkCloseFlic(show.bink);
	show.smacker = nullptr;
	show.bink = nullptr;
}

// The next film this installation has; false when there is none left.
bool NextFilm(Show& show)
{
	CloseFilm(show);
	while (show.film < show.films.size())
	{
		if (!show.playersReady)
		{
			SmkInitialize(nullptr, SCREEN_WIDTH, SCREEN_HEIGHT);
			BinkInitialize(nullptr, SCREEN_WIDTH, SCREEN_HEIGHT);
			show.playersReady = true;
		}
		const std::string name = show.films[show.film++];
		const UINT32 left = (SCREEN_WIDTH - 640) / 2, top = (SCREEN_HEIGHT - 480) / 2;
		// Intro.cpp's startVideo: a name with an ending plays as it is, any other as .bik first.
		std::string ending = name.size() > 4 ? name.substr(name.size() - 4) : std::string();
		for (char& c : ending) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
		const bool named = ending == ".bik" || ending == ".smk";
		std::string file = named ? name : name + ".bik";
		if ((!named || ending == ".bik") && FileExists(file.data()))
			show.bink = BinkPlayFlic(file.c_str(), left, top, BINK_FLIC_AUTOCLOSE | BINK_FLIC_CENTER_VERTICAL);
		file = named ? name : name + ".smk";
		if (!show.bink && (!named || ending == ".smk") && FileExists(file.data()))
			show.smacker = SmkPlayFlic(file.c_str(), left, top, TRUE);
		if (show.bink || show.smacker)
		{
			ColorFillVideoSurfaceArea(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
			std::fprintf(stderr, "[co-op client] ending film: %s\n", name.c_str());
			return true;
		}
	}
	return false;
}

void EndFilm(Show& show)
{
	CloseFilm(show);
	if (show.playersReady)
	{
		SmkShutdown();
		BinkShutdownVideo();
		show.playersReady = false;
	}
	show.mode = Mode::Credits;
	std::fputs("[co-op client] ending credits\n", stderr);
}

void BeginScene(Show& show)
{
	show.scene = show.page;
	show.began = show.now;
	show.leaving = 0;
	show.answeredAt = 0;
	// The tactical view and the scene share the one world a client can draw.
	ShutdownFullEngineCoopClientPresentation();
	auto stage = std::make_unique<CoopClientSceneStage>();
	BeginMusic(show);
	if (!stage->open(show.scene))
	{
		std::fprintf(stderr, "[co-op client] scene cannot be shown: number=%llu; map=%s\n",
			static_cast<unsigned long long>(show.scene.number), show.scene.map.c_str());
		if (show.scene.kind == CoopSceneKind::Ending && show.scene.film) { BeginFilm(show); return; }
		(void)SetMusicMode(show.musicBefore);
		CannotShow(show);
		show.mode = Mode::None;
		return;
	}
	show.stage = std::move(stage);
	show.speaker.open(&show.scene);
	show.player = std::make_unique<CoopScenePlayer>(static_cast<CoopSceneStageHost&>(show), show.scene, show.now);
	show.mode = Mode::Room;
	std::fprintf(stderr, "[co-op client] scene begins: number=%llu; scene=%u; map=%s; people=%u; beats=%u\n",
		static_cast<unsigned long long>(show.scene.number), unsigned(show.scene.scene), show.scene.map.c_str(),
		unsigned(show.scene.people.size()), unsigned(show.scene.beats.size()));
}

void AnswerQueen(Show& show, CoopSceneChoice choice)
{
	if (!show.player || !show.player->asking() || CoopClientBookOrderPending()) return;
	CoopSceneAnswer answer;
	answer.number = show.scene.number;
	answer.beat = show.player->beat();
	answer.choice = choice;
	CoopBookWriter order;
	WriteCoopSceneAnswer(order, answer);
	if (!SendCoopClientBookOrder(CoopSceneAnswerOrder, order)) return;
	show.answeredAt = show.now;
	show.answeredBeat = answer.beat;
}

bool Asking(const Show& show) noexcept
{
	// The box is down while the answer is on its way, and back should it get lost.
	return show.player && !show.leaving && show.player->asking() &&
		!(show.answeredAt && show.answeredBeat == show.player->beat() && show.now - show.answeredAt < TellAgain);
}

void RoomInput(Show& show, const InputAtom& event)
{
	if (show.leaving) return;
	const bool asking = Asking(show);
	if (event.usEvent == KEY_DOWN)
	{
		const UINT32 key = event.usParam;
		if (asking)
		{
			if (key == 'y' || key == ENTER) AnswerQueen(show, CoopSceneChoice::Yes);
			else if (key == 'n' || key == ESC) AnswerQueen(show, CoopSceneChoice::No);
			else if (key == 'l') AnswerQueen(show, CoopSceneChoice::Lie);
		}
		// Stock lets nobody leave the interrogation; everything else ends with Esc.
		else if (key == ESC && show.scene.mayLeave) show.leaving = show.now;
		else if (key == ESC || key == SPACE || key == ENTER) show.speaker.next();
		return;
	}
	const std::int32_t x = _EvMouseX(&event), y = _EvMouseY(&event);
	if (event.usEvent == LEFT_BUTTON_DOWN) show.pressed = asking ? show.question.buttonAt(x, y) : -1;
	else if (event.usEvent == LEFT_BUTTON_UP)
	{
		const std::int32_t button = asking ? show.question.buttonAt(x, y) : -1;
		if (asking && button >= 0 && button == show.pressed)
			AnswerQueen(show, button == 0 ? CoopSceneChoice::Yes : button == 1 ? CoopSceneChoice::No : CoopSceneChoice::Lie);
		else if (!asking) show.speaker.next();
		show.pressed = -1;
	}
}

void RoomFrame(Show& show)
{
	if (show.havePage && show.page.number == show.scene.number)
	{
		show.pageAt = show.now;
		if (show.page.beats.size() > show.scene.beats.size() || show.page.complete != show.scene.complete)
		{
			show.scene.beats = show.page.beats;
			show.scene.complete = show.page.complete;
			show.player->follow(show.scene);
		}
	}
	else if (!show.pageAt) show.pageAt = show.now;
	// Both went on without this player, or the connection is gone for longer.
	else if ((show.scene.kind == CoopSceneKind::Meanwhile || !show.scene.film) && show.now - show.pageAt > PageMayBeGone && !show.leaving) show.leaving = show.now;

	if (!show.leaving)
	{
		show.player->advance(show.now);
		if (show.player->over()) show.leaving = show.now;
	}
	StartFrameBufferRender();
	const bool drawn = show.stage->draw(*show.player);
	ColorFillVideoSurfaceArea(FRAME_BUFFER, 0, gsVIEWPORT_WINDOW_END_Y, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
	if (!show.leaving) show.speaker.draw(show.words, *show.player, show.now);
	if (Asking(show) && show.words.question)
	{
		FullEngineCoopClientMapMessageView view;
		view.text = show.words.question;
		view.buttons = {show.words.yes, show.words.no, show.words.lie};
		view.buttonCount = 3;
		view.pressed = show.pressed;
		view.wholeScreen = true;
		show.question.render(&view);
	}
	else show.question.render(nullptr);
	if (!show.note.empty() && show.now - show.noteAt < 4000)
	{
		SetFont(FONT12ARIAL);
		SetFontBackground(FONT_MCOLOR_BLACK);
		SetFontForeground(FONT_MCOLOR_LTYELLOW);
		SetFontShadow(DEFAULT_SHADOW);
		mprintf(12, 12, L"%ls", show.note.c_str());
	}
	ExecuteBaseDirtyRectQueue();
	EndFrameBufferRender();

	// Stock's fade in and out.
	const std::uint64_t in = show.now - show.began, out = show.leaving ? show.now - show.leaving : 0;
	const std::uint64_t dark = show.leaving ? (std::min)(out, FadeTime) : in < FadeTime ? FadeTime - in : 0;
	SetFrameFadeAlpha(static_cast<unsigned char>(dark * 255 / FadeTime));
	if (drawn && !(show.leaving && out >= FadeTime)) return;
	if (!drawn)
	{
		std::fputs("[co-op client] the scene's room cannot be drawn\n", stderr);
		CannotShow(show);
	}
	CloseRoom(show);
	if (show.scene.kind == CoopSceneKind::Ending && show.scene.film) { BeginFilm(show); return; }
	if (drawn) { Finish(show); return; }
	show.mode = Mode::None;
	(void)SetMusicMode(show.musicBefore);
	SetRenderFlags(RENDER_FLAG_FULL);
}

void FilmFrame(Show& show)
{
	bool all = false, one = false;
	InputAtom event;
	while (DequeueEvent(&event))
	{
		if (event.usEvent == KEY_DOWN && event.usParam == ESC) all = true;
		else if ((event.usEvent == KEY_DOWN && event.usParam == SPACE) || event.usEvent == LEFT_BUTTON_UP) one = true;
	}
	if (all) { EndFilm(show); return; }
	bool playing = false;
	if (show.smacker || show.bink)
	{
		playing = !one && (show.bink ? BinkPollFlics() : SmkPollFlics()) != FALSE;
		// Both players close a film that ran out by themselves.
		if (!playing && !one) { show.smacker = nullptr; show.bink = nullptr; }
	}
	if (!playing && !NextFilm(show)) { EndFilm(show); return; }
	InvalidateScreen();
}

void CreditsFrame(Show& show, std::uint64_t passed)
{
	// Stock's credits scroll by the game's clock, which stands still on a client.
	guiBaseJA2Clock += static_cast<UINT32>((std::min<std::uint64_t>)(passed, 200));
	if (CreditScreenHandle() == CREDIT_SCREEN) return;
	InputAtom event;
	while (DequeueEvent(&event)) {}
	Finish(show);
}

void BeginSmile(Show& show)
{
	show.smileDue = false;
	if (!show.smile.load("INTERFACE\\luckysmile.sti") || show.smile.get()->usNumberOfObjects < SmilePictures) return;
	show.mode = Mode::Smile;
	show.smileStep = 0;
	show.smileAt = show.now;
	(void)PlayJA2StreamingSampleFromFile("Sounds\\Sex.wav", RATE_11025, HIGHVOLUME, 1, MIDDLEPAN, nullptr);
}

void SmileFrame(Show& show)
{
	InputAtom event;
	while (DequeueEvent(&event)) {}
	if (show.smileStep < SmileSteps && show.now - show.smileAt > SmileStep) { show.smileAt = show.now; ++show.smileStep; }
	const HVOBJECT picture = show.smile.get();
	if (!picture || (show.smileStep >= SmileSteps && show.now - show.smileAt > SmileEnd))
	{
		show.smile.release();
		show.mode = Mode::None;
		SetRenderFlags(RENDER_FLAG_FULL);
		InvalidateScreen();
		return;
	}
	StartFrameBufferRender();
	ColorFillVideoSurfaceArea(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
	BltVideoObjectFromIndex(FRAME_BUFFER, show.smile.id,
		static_cast<UINT16>(show.smileStep < SmileStill ? 0 : show.smileStep % SmilePictures),
		(SCREEN_WIDTH - picture->pETRLEObject[0].usWidth) / 2, (SCREEN_HEIGHT - picture->pETRLEObject[0].usHeight) / 2,
		VO_BLT_SRCTRANSPARENCY, nullptr);
	EndFrameBufferRender();
}
}

void WatchCoopClientScenes(const CoopClientSceneWords& words) noexcept
{
	try
	{
		Show& show = State();
		show.words = words;
		show.now = Now();
		ReadPages(show);
		TellServer(show);
	}
	catch (...) {}
}

bool CoopClientSceneFrame() noexcept
{
	Show& show = State();
	try
	{
		if (show.mode == Mode::None && !RoomDue(show) && !show.smileDue) return false;
		// No words yet: the co-op screens have not run, so the engine still starts up.
		if (!show.words.yes || !FullEngineCoopClientMapBoxesReady()) return false;
		const std::uint64_t before = show.now;
		show.now = Now();
		if (show.mode == Mode::None)
		{
			ReadPages(show);
			if (RoomDue(show))
			{
				if (SomebodySpeaks(show)) return false;
				show.pageAt = show.now;
				BeginScene(show);
			}
			else if (show.smileDue) BeginSmile(show);
			if (show.mode == Mode::None) return false;
		}
		ServeCoopClientBook([](const wchar_t* text) { State().note = text ? text : L""; State().noteAt = Now(); });
		ReadPages(show);
		if (show.mode == Mode::Room)
		{
			InputAtom event;
			while (DequeueEvent(&event)) RoomInput(show, event);
			RoomFrame(show);
		}
		else if (show.mode == Mode::Film) FilmFrame(show);
		else if (show.mode == Mode::Credits) CreditsFrame(show, show.now - before);
		else if (show.mode == Mode::Smile) SmileFrame(show);
		InvalidateScreen();
		return true;
	}
	catch (...) {}
	// Out of memory at the worst: the player goes on without the scene.
	CloseFilm(show);
	CloseRoom(show);
	show.finished = show.scene.number;
	show.toldAt = 0;
	show.smileDue = false;
	show.mode = Mode::None;
	SetRenderFlags(RENDER_FLAG_FULL);
	return false;
}

bool CoopClientSceneShown() noexcept { return State().mode != Mode::None; }
bool CoopClientSceneHidesCursor() noexcept
{
	const Mode mode = State().mode;
	return mode == Mode::Film || mode == Mode::Credits || mode == Mode::Smile;
}

bool TakeCoopClientLanding(std::uint64_t worldGeneration, CoopLanding& landing) noexcept
{
	Show& show = State();
	if (!show.landingDue || show.landing.worldGeneration != worldGeneration) return false;
	show.landingDue = false;
	if (Now() - show.landingAt > LandingWaits) return false;
	try { landing = show.landing; }
	catch (...) { return false; }
	return true;
}

CoopClientSceneBox CoopClientSceneBoxFor(std::uint64_t meanwhile) noexcept
{
	Show& show = State();
	const std::uint64_t now = Now();
	if (show.boxFor != meanwhile) { show.boxFor = meanwhile; show.boxSince = now; }
	constexpr std::uint64_t Mask = 0xFFFFF;
	if (!show.havePage || show.page.kind != CoopSceneKind::Meanwhile || (show.page.number & Mask) != (meanwhile & Mask))
		return now - show.boxSince < BoxWaits ? CoopClientSceneBox::Wait : CoopClientSceneBox::Text;
	if (show.page.number == show.broken && show.page.number != show.finished) return CoopClientSceneBox::Broken;
	if (show.page.stage == CoopSceneStage::Asked) return CoopClientSceneBox::Ask;
	return show.page.number == show.finished && show.page.othersWatch ? CoopClientSceneBox::OthersWatch : CoopClientSceneBox::Wait;
}

bool PlayCoopClientScene() noexcept
{
	Show& show = State();
	if (!show.havePage || show.page.stage != CoopSceneStage::Asked || CoopClientBookOrderPending()) return false;
	try
	{
		SendNumber(CoopScenePlayOrder, show.page.number);
		return true;
	}
	catch (...) { return false; }
}

void LeaveCoopClientScene() noexcept
{
	Show& show = State();
	if (!show.havePage) return;
	show.finished = show.page.number;
	show.toldAt = 0;
}
