#include "types.h"
#include "GameSettings.h"
#include "strategicmap.h"
#include "strategic.h"
#include "Campaign Types.h"
#include "Font.h"
#include "Font Control.h"
#include "Ja2/CoopClientPlaceNames.h"
#include "Ja2/FullEngineCoopClientPresentationInventory.h"
#include "MemMan.h"
#include "Queen Command.h"
#include "Tactical Save.h"
#include "WordWrap.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = FALSE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "%s\n", message ? message : ""); std::exit(1); }
extern CHAR16 gzSectorNames[256][4][MAX_SECTOR_NAME_LENGTH];
extern HVOBJECT FontObjs[MAX_FONTS];

int failures = 0;

template <std::size_t N>
void CheckShortened(const wchar_t* input, UINT32 width, const wchar_t* expected)
{
    struct Guarded { wchar_t before[4]; wchar_t text[N]; wchar_t after[4]; } value;
    std::fill(std::begin(value.before), std::end(value.before), L'!');
    std::fill(std::begin(value.text), std::end(value.text), L'?');
    std::fill(std::begin(value.after), std::end(value.after), L'!');
    if (std::wcslen(input) >= N) std::exit(1);
    std::wcscpy(value.text, input);
    if (!ReduceStringLength(value.text, width, 0) ||
        std::wcscmp(value.text, expected) != 0 ||
        StringPixLength(value.text, 0) > width ||
        !std::all_of(std::begin(value.before), std::end(value.before), [](wchar_t c) { return c == L'!'; }) ||
        !std::all_of(std::begin(value.after), std::end(value.after), [](wchar_t c) { return c == L'!'; }))
    {
        ++failures;
        std::printf("FAIL: native label clipping for capacity %zu, width %u\n", N, width);
    }
}

void CheckShortenedTownLabel()
{
    auto* table = CreateEnglishTransTable();
    if (!table || !InitializeFontManager(8, table)) std::exit(1);
    std::vector<ETRLEObject> glyphs(table->usNumberOfSymbols);
    MemFree(table); // The native manager owns the shared translation data.
    for (auto& glyph : glyphs) glyph.usWidth = 6;
    glyphs[GetIndex(L'.')].usWidth = 2;
    SGPVObject font{};
    font.usNumberOfObjects = static_cast<UINT16>(glyphs.size());
    font.pETRLEObject = glyphs.data();
    FontObjs[0] = &font;

    // RenderTownIDString supplies 80 characters, not 1024. A large canary
    // catches the old distant terminator write deterministically even without ASan.
    struct Guarded { wchar_t before[4]; wchar_t text[80]; wchar_t after[1024]; } value;
    std::fill(std::begin(value.before), std::end(value.before), L'!');
    std::fill(std::begin(value.text), std::end(value.text), L'?');
    std::fill(std::begin(value.after), std::end(value.after), L'!');
    std::wcscpy(value.text, L"B13: Drassen Airport");
    if (!ReduceStringLength(value.text, 80, 0) ||
        std::wcscmp(value.text, L"B13: Drassen...") != 0 ||
        !std::all_of(std::begin(value.before), std::end(value.before), [](wchar_t c) { return c == L'!'; }) ||
        !std::all_of(std::begin(value.after), std::end(value.after), [](wchar_t c) { return c == L'!'; }))
    {
        ++failures;
        std::puts("FAIL: shortened native town label overwrote caller buffer or changed clipping");
    }
    CheckShortened<80>(L"B13: Drassen Airport", 80, L"B13: Drassen...");
    CheckShortened<4>(L"ABC", 18, L"ABC");
    CheckShortened<4>(L"ABC", 12, L"...");
    CheckShortened<2>(L"W", 3, L".");
    CheckShortened<3>(L"WW", 4, L"..");
    CheckShortened<4>(L"ABC", 0, L"");
    CheckShortened<4>(L"ABC", 1, L"");
    CheckShortened<1>(L"", 0, L"");
    CheckShortened<80>(L"%s 100% ABC", 48, L"%s 100%...");
    CheckShortened<16>(L"\u00e9\u00e9\u00e9\u00e9\u00e9\u00e9\u00e9\u00e9", 24, L"\u00e9\u00e9\u00e9...");
    const std::wstring longLabel(2000, L'A');
    const std::wstring longExpected = std::wstring(1500, L'A') + L"...";
    CheckShortened<2001>(longLabel.c_str(), 9006, longExpected.c_str());

    wchar_t sentinel = L'!';
    wchar_t unterminated[3] = {L'A', L'B', L'C'};
    if (ReduceStringLength(&sentinel, 0, 1, 0) || sentinel != L'!' ||
        ReduceStringLength(nullptr, 80, 1, 0) ||
        ReduceStringLength(unterminated, 1, 0) ||
        !std::equal(std::begin(unterminated), std::end(unterminated), L"ABC"))
    {
        ++failures;
        std::puts("FAIL: invalid label storage must be rejected without mutation");
    }
    // Zero-width glyphs still advance through a bounded input.
    glyphs[GetIndex(L'A')].usWidth = 0;
    CheckShortened<8>(L"AAAWW", 6, L"AAA...");
    FontObjs[0] = nullptr;
    ShutdownFontManager();
}
template <std::size_t N>
void CheckLabel(INT16 x, INT16 y, INT8 z, const wchar_t* expected)
{
    struct Guarded { wchar_t before[4]; wchar_t text[N]; wchar_t after[64]; } value;
    std::fill(std::begin(value.before), std::end(value.before), L'!');
    std::fill(std::begin(value.text), std::end(value.text), L'?');
    std::fill(std::begin(value.after), std::end(value.after), L'!');
    GetSectorIDString(x, y, z, value.text, FALSE);
    const bool intact = std::all_of(std::begin(value.before), std::end(value.before), [](wchar_t c) { return c == L'!'; }) &&
        std::all_of(std::begin(value.after), std::end(value.after), [](wchar_t c) { return c == L'!'; });
    if (!intact || value.text[N - 1] != L'\0' || std::wcscmp(value.text, expected) != 0)
    { ++failures; std::printf("FAIL: native sector label does not respect capacity %zu\n", N); }
}

// A client names a sector as its team knows it, from the server's record.
void CheckNamesOfTheRecord()
{
    const std::size_t place = SECTOR(3, 6), site = SECTOR(2, 4);
    const auto namedAs = [](std::size_t sector, const wchar_t* expected) {
        wchar_t name[64] = {};
        GetSectorIDString(static_cast<INT16>(SECTORX(sector)), static_cast<INT16>(SECTORY(sector)), 0, name, FALSE);
        return std::wcsstr(name, expected) != nullptr;
    };
    const auto check = [](bool condition, const char* message) {
        if (!condition) { ++failures; std::printf("FAIL: %s\n", message); }
    };
    for (const std::size_t sector : {place, site})
        for (int name = 0; name < 4; ++name)
            std::wcscpy(gzSectorNames[sector][name], name < 2 ? L"Woods" : L"Farm");
    const INT16 keptSite = pSamList[0];
    pSamList[0] = static_cast<INT16>(site);

    auto record = std::make_unique<CoopSession::CoopCampaignKnowledge>();
    TellStockWhatTheTeamKnows(*record);
    check(namedAs(place, L"Woods") && namedAs(site, L"Woods") && gfHiddenTown[1] == FALSE,
        "a client's team that has been nowhere knows no place by its name");
    record->sectors[place].visited = true;
    record->towns[1].known = true;
    record->samCount = 1;
    record->sams[0].sector = static_cast<std::uint8_t>(site);
    TellStockWhatTheTeamKnows(*record);
    check(namedAs(place, L"Farm") && namedAs(site, L"Farm") && gfHiddenTown[1] == TRUE,
        "where the team has been, and a SAM site it found, have stock's other name");
    *record = {};
    TellStockWhatTheTeamKnows(*record);
    check(namedAs(place, L"Woods") && namedAs(site, L"Woods") && gfHiddenTown[1] == FALSE,
        "and another campaign's record starts over");

    pSamList[0] = keptSite;
    for (const std::size_t sector : {place, site})
        for (auto& name : gzSectorNames[sector]) name[0] = L'\0';
}

// What the map asks stock about a sector below the ground, and the file of its picture.
void CheckWhatLiesBelow()
{
    const auto check = [](bool condition, const char* message) {
        if (!condition) { ++failures; std::printf("FAIL: %s\n", message); }
    };
    const auto file = [](INT16 x, INT16 y, INT8 z, const char* expected) {
        CHAR8 name[64] = {};
        GetMapFileName(x, y, z, name, sizeof(name), FALSE, TRUE);
        return std::strcmp(name, expected) == 0;
    };
    CoopSession::CoopMapDetails details;
    details.otherMap[0][SECTOR(13, 4)] = details.otherMap[1][SECTOR(10, 1)] = true;
    TellStockWhatLiesBelow({{1, static_cast<std::uint8_t>(SECTOR(10, 1)), 6, false}, {2, static_cast<std::uint8_t>(SECTOR(9, 10)), 0, true}}, details);
    const UNDERGROUND_SECTORINFO* const cellar = FindUnderGroundSector(10, 1, 1);
    const UNDERGROUND_SECTORINFO* const lair = FindUnderGroundSector(9, 10, 2);
    check(cellar && cellar->fVisited && !cellar->ubNumCreatures && lair && lair->fVisited && lair->ubNumCreatures &&
        !FindUnderGroundSector(9, 10, 1), "stock knows the lower sectors the server told of, and no other");
    check(GetSectorFlagStatus(10, 1, 1, SF_ALREADY_VISITED) && !GetSectorFlagStatus(9, 10, 1, SF_ALREADY_VISITED) &&
        GetNumberOfVisibleWorldItemsFromSectorStructureForSector(10, 1, 1) == 6, "where the team has been, and what lies there");
    check(file(13, 4, 0, "D13_a.DAT") && file(12, 4, 0, "D12.DAT") && file(10, 1, 1, "A10_b1_a.DAT") && file(9, 10, 2, "J9_b2.DAT"),
        "a picture of the map the campaign uses there");
    TellStockWhatLiesBelow({}, {});
    check(!FindUnderGroundSector(10, 1, 1) && file(13, 4, 0, "D13.DAT"), "and another campaign's page starts over");
}

void CheckOptionalFontLookup()
{
    const auto check = [](bool condition, const char* message) {
        if (!condition) { ++failures; std::printf("FAIL: %s\n", message); }
    };
    INT16 index = 123;
    check(!TryGetIndex(L'A', &index) && index == 123 && !TryGetIndex(L'A', nullptr),
        "optional glyph lookup rejects an unloaded manager without touching output");
    auto services = MakeFullEngineCoopClientPresentationInventoryNativeServices();
    const std::uint16_t text[] = {'A',0};
    const auto previousFontsInit = gfFontsInit;
    const auto previousTinyFont = TINYFONT1;
    gfFontsInit = FALSE;
    check(!services.text(text,{0,0,20,20},FullEngineCoopClientInventoryPaint::Text,nullptr),
        "native inventory text refuses an uninitialized font service before framebuffer access");
    gfFontsInit = TRUE; TINYFONT1 = 0;
    check(!services.text(text,{0,0,20,20},FullEngineCoopClientInventoryPaint::Text,nullptr),
        "native inventory text refuses an unloaded font object before framebuffer access");
    gfFontsInit = previousFontsInit; TINYFONT1 = previousTinyFont;
    auto* symbols = static_cast<UINT16*>(MemAlloc(32769 * sizeof(UINT16)));
    if (!symbols) std::exit(1);
    std::fill_n(symbols,32769,UINT16('A'));
    symbols[1] = '?'; symbols[2] = 'A'; symbols[32767] = 'B'; symbols[32768] = 'C';
    FontTranslationTable table{32769,symbols};
    if (!InitializeFontManager(8,&table)) std::exit(1);
    check(TryGetIndex(L'A',&index) && index == 0 && GetIndex(L'A') == 0,
        "optional lookup preserves first-match valid mapping and legacy lookup behavior");
    check(TryGetIndex(L'?',&index) && index == 1 && TryGetIndex(L'B',&index) && index == 32767,
        "optional lookup accepts fallback glyph and largest representable glyph index");
    index = 123;
    check(!TryGetIndex(L'Z',&index) && index == 123 && !TryGetIndex(L'C',&index) && index == 123,
        "unknown codepoint or unrepresentable glyph index preserves caller output");
    if (sizeof(CHAR16) > 2)
        check(!TryGetIndex(static_cast<CHAR16>(0x10000),&index) && index == 123,
            "out-of-range native character cannot truncate into a valid BMP glyph");
    ShutdownFontManager();
    check(!TryGetIndex(L'B',&index) && index == 123,
        "font shutdown revokes lookup without retaining freed translation storage");
}

int main()
{
    CheckNamesOfTheRecord();
    CheckWhatLiesBelow();
    CheckOptionalFontLookup();
    // The native talking-face overlay uses this exact 50-character capacity.
    for (auto& name : gzSectorNames[SECTOR(13, 9)])
        std::wmemcpy(name, L"Alma", 5);
    CheckLabel<50>(13, 9, 0, L"I13: Alma");
    CheckLabel<10>(13, 9, 0, L"I13: Alma");
    CheckLabel<6>(13, 9, 0, L"I13: ");
    CheckLabel<1>(13, 9, 0, L"");
    CheckLabel<1>(0, 9, 0, L"");
    for (auto& name : gzSectorNames[SECTOR(13, 9)])
    {
        std::fill(std::begin(name), std::end(name) - 1, L'x');
        name[MAX_SECTOR_NAME_LENGTH - 1] = L'\0';
    }
    const std::wstring truncated = L"I13: " + std::wstring(44, L'x');
    CheckLabel<50>(13, 9, 0, truncated.c_str());
    for (auto& name : gzSectorNames[SECTOR(13, 9)])
        std::wmemcpy(name, L"%s 100%", 8);
    CheckLabel<50>(13, 9, 0, L"I13: %s 100%");
    for (const auto x : {-1, 0, 17}) CheckLabel<1>(x, 9, 0, L"");
    for (const auto y : {-1, 0, 17}) CheckLabel<1>(13, y, 0, L"");
    for (const auto z : {-1, 4}) CheckLabel<1>(13, 9, z, L"");
    wchar_t sentinel = L'!';
    GetSectorIDString(13, 9, 0, &sentinel, 0, FALSE);
    GetSectorIDString(13, 9, 0, nullptr, 50, FALSE);
    if (sentinel != L'!') ++failures;
    CheckShortenedTownLabel();
    if (failures) return 1;
    std::puts("native sector label tests: ok");
    return 0;
}
