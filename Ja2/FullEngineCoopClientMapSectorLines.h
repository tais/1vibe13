#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_SECTOR_LINES_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_SECTOR_LINES_H

#include "FullEngineCoopClientMapKnowledge.h"

#include <Multiplayer/CoopCampaignMap.h>

#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <string>
#include <utility>
#include <vector>

// Stock's words for its sector information box; the Screen gives them.
struct FullEngineCoopClientMapSectorTexts
{
	const wchar_t* const* towns = nullptr;    // pTownNames, by town id
	std::size_t townCount = 0;
	const wchar_t* const* land = nullptr;     // pLandTypeStrings
	const wchar_t* const* town = nullptr;     // pwTownInfoStrings
	const wchar_t* const* mine = nullptr;     // pwMineStrings
	const wchar_t* const* sector = nullptr;   // pwMiscSectorStrings
	const wchar_t* noFacilities = nullptr;    // sFacilitiesStrings[0]
	const wchar_t* noTraining = nullptr;      // New113HAMMessage[19]
	const wchar_t* inventory = nullptr;       // pMapPopUpInventoryText[0], [1]
	const wchar_t* exit = nullptr;
	std::wstring (*money)(std::int32_t) = nullptr;   // FormatMoney
	bool complete() const noexcept
	{
		return towns && land && town && mine && sector && noFacilities && noTraining && inventory && exit && money;
	}
};

// What every machine knows about a sector from the game's own data files.
struct FullEngineCoopClientMapSectorPlace
{
	std::uint8_t town = 0;                 // stock's town id, 0 outside the towns
	std::wstring title, name;              // of the sector without a mine's, and its short name ("A9")
	std::vector<std::wstring> facilities;  // those shown, in stock's order
	bool trainsMilitia = false;            // a facility here can train militia
	unsigned prisonCapacity = 0;
	std::wstring townMine;                 // the short name of the town's mine sector, if it has one
	std::wstring mineName, mineral;        // for a mine: its town and kind, and its ore
};

// Stock's sector information box, line by line (Map Screen Interface TownMine
// Info.cpp): the mine's box with Mines on, else the town's or the open
// country's, then the lines every sector has. A line is a yellow label and a
// white value; the first is the green title. Pure, so stock's rules are
// unit-tested without the renderer.
class FullEngineCoopClientMapSectorLines
{
public:
	struct Line
	{
		std::wstring label, value;
		bool operator==(const Line& other) const noexcept { return label == other.label && value == other.value; }
	};
	using Lines = std::vector<Line>;
	using Texts = FullEngineCoopClientMapSectorTexts;
	using Place = FullEngineCoopClientMapSectorPlace;

	static Lines build(const CoopSession::CoopCampaignKnowledge& record, const CoopSession::CoopCampaignMap* map,
		std::size_t sector, bool mines, const Place& place, const Texts& texts)
	{
		Lines lines;
		if (!record.available || sector >= record.sectors.size() || !texts.complete()) return lines;
		const auto& known = record.sectors[sector];
		const auto* const mine = mines ? FullEngineCoopClientMapKnowledge::mineAt(record, sector) : nullptr;
		if (mine != nullptr) addMine(lines, record, *mine, place, texts);
		else if (place.town != 0 && place.town < record.towns.size()) addTown(lines, record, sector, place, texts);
		else addCountry(lines, place, texts);
		addCommon(lines, record, map, sector, place, texts);
		lines.push_back({label(texts.sector[2]), std::to_wstring(known.items)});
		return lines;
	}

	// Below the ground stock names no more than the sector and what lies there
	// (CreateDestroyTownInfoBox: AddSectorToBox, AddItemsInSectorToBox).
	static Lines below(std::uint8_t level, unsigned items, const std::wstring& name, const Texts& texts)
	{
		if (!texts.complete()) return {};
		return {{label(texts.sector[1]), name + L"-" + std::to_wstring(static_cast<unsigned>(level))},
			{label(texts.sector[2]), std::to_wstring(items)}};
	}

	// AddIntelAndQuestTextToBox: under all the others.
	static void addIntel(Lines& lines, const std::vector<std::wstring>& known, const Texts& texts)
	{
		if (lines.empty()) return;
		for (std::size_t at = 0; at < known.size(); ++at)
			lines.push_back({at ? std::wstring() : label(texts.sector[8]), known[at]});
	}

private:
	static std::wstring label(const wchar_t* text) { return std::wstring(text) + L":"; }
	static std::wstring percent(unsigned value) { return std::to_wstring(value) + L"%"; }
	static std::wstring money(const Texts& texts, std::uint32_t value)
	{
		return texts.money(static_cast<std::int32_t>(value > INT32_MAX ? INT32_MAX : value));
	}
	template <class... Values> static std::wstring format(const wchar_t* text, Values... values)
	{
		wchar_t out[128] = {};
		return (std::swprintf)(out, 128, text, values...) > 0 ? std::wstring(out) : std::wstring();
	}

	// AddTextToTownBox.
	static void addTown(Lines& lines, const CoopSession::CoopCampaignKnowledge& record, std::size_t sector,
		const Place& place, const Texts& texts)
	{
		const auto& town = record.towns[place.town];
		lines.push_back({place.title, {}});
		lines.push_back({});
		lines.push_back({label(texts.sector[1]), place.name});
		// A town nobody has found yet is no more than its sector.
		if (!town.known) return;
		lines.push_back({label(texts.town[0]), std::to_wstring(town.sectors)});
		addFacilities(lines, place, texts, true);
		if (record.sectors[sector].controlShown) lines.push_back({label(texts.town[2]), percent(town.control)});
		if (town.loyaltyShown) lines.push_back({label(texts.town[5]), percent(town.loyalty)});
		if (!place.townMine.empty()) lines.push_back({label(texts.town[4]), place.townMine});
		const auto* const prison = FullEngineCoopClientMapKnowledge::prisonAt(record, sector);
		if (prison == nullptr) return;
		int prisoners = 0;
		for (const auto count : prison->prisoners) prisoners += count;
		lines.push_back({label(texts.town[12]), format(texts.town[13], prisoners, static_cast<int>(place.prisonCapacity))});
		for (std::size_t kind = 0; kind < prison->prisoners.size(); ++kind)
			if (prison->prisoners[kind])
				lines.push_back({{}, format(texts.town[14 + kind], static_cast<int>(prison->prisoners[kind]))});
	}

	// AddTextToMineBox.
	static void addMine(Lines& lines, const CoopSession::CoopCampaignKnowledge& record,
		const CoopSession::CoopCampaignKnowledgeMine& mine, const Place& place, const Texts& texts)
	{
		lines.push_back({place.mineName, {}});
		lines.push_back({});
		lines.push_back({label(texts.sector[1]), place.name});
		lines.push_back({label(texts.mine[9]), texts.mine[mine.empty ? 5 : mine.shutDown ? 6 : mine.runningOut ? 7 : 8]});
		if (mine.empty) return;
		lines.push_back({label(texts.mine[3]), money(texts, mine.income)});
		lines.push_back({label(texts.mine[4]), money(texts, mine.potential)});
		if (mine.productive)
			lines.push_back({label(texts.mine[10]), percent(FullEngineCoopClientMapKnowledge::rate(mine))});
		if (mine.town < record.towns.size())
		{
			const auto& town = record.towns[mine.town];
			lines.push_back({label(texts.mine[12]), percent(town.control)});
			if (town.loyaltyShown) lines.push_back({label(texts.mine[13]), percent(town.loyalty)});
		}
		lines.push_back({label(texts.mine[11]), place.mineral});
	}

	// AddTextToBlankSectorBox.
	static void addCountry(Lines& lines, const Place& place, const Texts& texts)
	{
		lines.push_back({place.title, {}});
		lines.push_back({});
		lines.push_back({label(texts.sector[1]), place.name});
		addFacilities(lines, place, texts, false);
	}

	// AddFacilitiesToBox: the first beside its label, the others below it. Only
	// a town says that it has none.
	static void addFacilities(Lines& lines, const Place& place, const Texts& texts, bool town)
	{
		if (place.facilities.empty() && town) lines.push_back({label(texts.town[8]), texts.noFacilities});
		for (std::size_t facility = 0; facility < place.facilities.size(); ++facility)
			lines.push_back({facility ? std::wstring() : label(texts.town[8]), place.facilities[facility]});
	}

	// AddCommonInfoToBox.
	static void addCommon(Lines& lines, const CoopSession::CoopCampaignKnowledge& record,
		const CoopSession::CoopCampaignMap* map, std::size_t sector, const Place& place, const Texts& texts)
	{
		using Enemies = CoopSession::CoopCampaignEnemyKnowledge;
		const auto& known = record.sectors[sector];
		if (known.controlShown)
		{
			lines.push_back({label(texts.sector[4]), texts.sector[known.enemyControlled ? 6 : 5]});
			// The militia comes with its own record; stock's word until it is here.
			std::wstring militia = texts.sector[3];
			if (map != nullptr && map->available)
			{
				const auto& ranks = map->militia[sector];
				const unsigned total = unsigned(ranks[0]) + ranks[1] + ranks[2];
				militia = std::to_wstring(total);
				if (total)
					militia += L" (" + std::to_wstring(ranks[0]) + L"/" + std::to_wstring(ranks[1]) + L"/" +
						std::to_wstring(ranks[2]) + L")";
			}
			lines.push_back({label(texts.town[11]), std::move(militia)});
			lines.push_back({label(texts.town[10]),
				place.trainsMilitia ? percent(known.militiaTraining) : std::wstring(texts.noTraining)});
		}
		lines.push_back({label(texts.sector[0]), known.enemies == Enemies::Unknown ? std::wstring(texts.sector[3])
			: known.enemies == Enemies::Somebody ? std::wstring(L"?") : std::to_wstring(known.enemyCount)});
		// The SAM site's condition and its software; stock's text has its own colon.
		if (const auto* const sam = FullEngineCoopClientMapKnowledge::samAt(record, sector))
			lines.push_back({texts.sector[7],
				std::to_wstring(int(sam->condition)) + L" / " + std::to_wstring(int(sam->hackStatus))});
	}
};

#endif
