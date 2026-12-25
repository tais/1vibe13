#include "types.h"
#include "CoopClientMirror.h"

#include "CoopCampaignSectionData.h"
#include "CoopClientBook.h"
#include "email.h"
#include "LaptopGate.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>

using namespace CoopSession;

namespace
{
struct Mirror
{
	CoopCampaignSectionStore store;
	// The revision of each section that stock's data holds; 0 = not loaded.
	std::array<std::uint64_t, CoopCampaignSectionCount> loaded{};
	// The index page that was read last.
	std::uint64_t index = 0;
	// The chapter's changes when it was read: nothing new, nothing to try again.
	std::uint64_t changes = 0;
	bool told = false;
	std::uint64_t toldAt = 0;
	// The newest mail this player was shown or told of.
	INT32 newestMail = -1;
	UINT32 newestDate = 0;
};

Mirror& TheMirror()
{
	static const std::unique_ptr<Mirror> mirror = std::make_unique<Mirror>();
	return *mirror;
}

std::uint64_t Now()
{
	return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
}

void Tell(Mirror& mirror)
{
	CoopBookWriter order;
	mirror.store.writeHave(order);
	if (!SendCoopClientBookOrder(CoopCampaignHaveOrder, order)) return;
	mirror.told = true;
	mirror.toldAt = Now();
}

// Stock says "you have new mail" for a mail that comes while the game runs.
void NoticeNewMail(Mirror& mirror)
{
	bool unseen = false;
	for (EmailPtr mail = pEmailList; mail; mail = mail->Next)
	{
		const bool newer = mail->iDate > mirror.newestDate ||
			(mail->iDate == mirror.newestDate && mail->iId > mirror.newestMail);
		if (newer && !mail->fRead) unseen = true;
	}
	for (EmailPtr mail = pEmailList; mail; mail = mail->Next)
		if (mail->iDate > mirror.newestDate || (mail->iDate == mirror.newestDate && mail->iId > mirror.newestMail))
		{
			mirror.newestDate = mail->iDate;
			mirror.newestMail = mail->iId;
		}
	if (unseen) fNewMailFlag = TRUE;
}

// Puts one section into stock's data if it changed, or if it differs and `all`.
bool LoadSection(Mirror& mirror, CoopCampaignSection section, bool all)
{
	std::uint64_t& loaded = mirror.loaded[static_cast<std::size_t>(section)];
	const std::uint64_t revision = mirror.store.revision(section);
	if (!revision || (!all && loaded == revision)) return false;
	std::vector<std::uint8_t> wanted, present;
	if (!mirror.store.section(section, wanted)) return false;
	// What a page already did itself in the copy, as stock does, is not done twice.
	const bool replace = !CaptureCoopCampaignSection(section, present) || present != wanted;
	const bool replaced = replace && LoadCoopCampaignSection(section, wanted);
	if (replace && !replaced && loaded != revision)
		std::fprintf(stderr, "[co-op] campaign section %u does not fit this game (%u bytes)\n",
			static_cast<unsigned>(section), static_cast<unsigned>(wanted.size()));
	loaded = revision;
	if (replaced && section == CoopCampaignSection::Mail) NoticeNewMail(mirror);
	return replaced;
}

// Some sections are put on top of others: the laptop's record knows how far the
// lists of A.I.M. and M.E.R.C. reach, a merc needs the options and the profile.
bool Load(Mirror& mirror, CoopClientMirrorHold hold, bool all)
{
	gLaptopGate.mirror = true;
	bool replaced = false;
	for (std::size_t i = 0; i < CoopCampaignSectionCount; ++i)
	{
		const auto section = static_cast<CoopCampaignSection>(i);
		// Asked in every frame while a page holds it, so before the bytes are copied and compared.
		if (hold && hold(section)) continue;
		if (LoadSection(mirror, section, all)) replaced = true;
	}
	return replaced;
}

// Takes in what came for the copy.
void Receive(Mirror& mirror)
{
	// The page of the orders is the first sign of a connection.
	if (!CoopClientBookPage(CoopBookChapter::Orders))
	{
		mirror.told = false;
		mirror.index = 0;
		mirror.store.disconnected();
		return;
	}
	if (!mirror.told) Tell(mirror);
	const CoopBookPage* const index = CoopClientBookPage(CoopBookChapter::Campaign, CoopCampaignIndexPage);
	if (!index || (index->revision == mirror.index && !mirror.store.incomplete())) return;
	// The server thought a block was here that is not. Once in a while, not every frame.
	if (mirror.store.incomplete() && Now() - mirror.toldAt > 2000) Tell(mirror);
	const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::Campaign);
	if (changes == mirror.changes) return;
	mirror.changes = changes;
	(void)mirror.store.receive([](std::uint8_t number) {
		const CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::Campaign, number);
		return page ? &page->bytes : nullptr;
	});
	mirror.index = index->revision;
}
}

void ServeCoopClientMirror() noexcept
{
	try
	{
		Mirror& mirror = TheMirror();
		Receive(mirror);
		// With the laptop closed only the mail is put in its place: stock's map shows a new one.
		if (gLaptopGate.orders || !LoadSection(mirror, CoopCampaignSection::Mail, false)) return;
		const Email* mail = pEmailList;
		while (mail && mail->fRead) mail = mail->Next;
		// The other player has read them all.
		if (!mail) fNewMailFlag = FALSE;
	}
	catch (...) {}
}

bool CoopClientNewMail() noexcept { return fNewMailFlag != FALSE; }

bool CoopClientMirrorHas(std::uint64_t order) noexcept
{
	return TheMirror().store.has(order);
}

bool CoopClientMirrorComplete() noexcept
{
	return TheMirror().store.complete();
}

bool LoadCoopClientMirror(CoopClientMirrorHold hold) noexcept
{
	try { return Load(TheMirror(), hold, false); }
	catch (...) { return false; }
}

bool ReloadCoopClientMirror(CoopClientMirrorHold hold) noexcept
{
	try { return Load(TheMirror(), hold, true); }
	catch (...) { return false; }
}

void ReleaseCoopClientMirror() noexcept
{
	try
	{
		UnloadCoopCampaignMercs();
		TheMirror().loaded[static_cast<std::size_t>(CoopCampaignSection::Mercs)] = 0;
	}
	catch (...) {}
}

bool CoopClientMirrorSection(CoopCampaignSection section, std::vector<std::uint8_t>& bytes) noexcept
{
	try { return TheMirror().store.section(section, bytes); }
	catch (...) { return false; }
}
