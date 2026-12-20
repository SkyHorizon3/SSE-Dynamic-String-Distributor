#include "Manager.h"
#include "RefreshEvents.h"
#include "Utils.h"

namespace
{
	Refresh::Events events;
	Refresh::ConditionalIndex tracked;
	std::atomic_bool reset{ true };

	struct LoadedSink final : RE::BSTEventSink<RE::TESObjectLoadedEvent>, RE::BSTEventSink<RE::TESCellAttachDetachEvent>
	{
		RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* event,
			RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override
		{
			if (event)
				events.notify(event->formID, event->loaded);
			return RE::BSEventNotifyControl::kContinue;
		}
		RE::BSEventNotifyControl ProcessEvent(const RE::TESCellAttachDetachEvent* event,
			RE::BSTEventSource<RE::TESCellAttachDetachEvent>*) override
		{
			if (event && event->reference)
				events.notify(event->reference->formID, event->attached);
			return RE::BSEventNotifyControl::kContinue;
		}
	};

}

void Manager::installReferenceEvents()
{
	if (m_updateInterval <= 0.0f)
		return;

	static LoadedSink sink;
	auto holder = RE::ScriptEventSourceHolder::GetSingleton();
	holder->AddEventSink<RE::TESObjectLoadedEvent>(&sink);
	holder->AddEventSink<RE::TESCellAttachDetachEvent>(&sink);
}

void Manager::resetReferences()
{
	events.clear();
	reset = true;
}

void Manager::refreshReferences()
{
	static RE::FormID lastCell{};
	static bool wasInterior{};
	auto player = RE::PlayerCharacter::GetSingleton();
	auto cell = player ? player->GetParentCell() : nullptr;
	auto tes = RE::TES::GetSingleton();
	if (!tes || !cell || !cell->IsAttached())
		return;

	// Keep only IDs between updates. Resolve references on the game thread.
	const auto resolve = [cell](RE::FormID id) {
		auto ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
		if (!supportsConditions(ref))
			return static_cast<RE::TESObjectREFR*>(nullptr);
		auto parent = ref->GetParentCell();
		if (parent && (!parent->IsAttached() ||
			(parent != cell && (parent->IsInteriorCell() || cell->IsInteriorCell()))))
			return static_cast<RE::TESObjectREFR*>(nullptr);
		return ref;
	};

	std::vector<RE::FormID> seed;
	const auto collect = [&](RE::TESObjectREFR* ref) {
		if (supportsConditions(ref))
			seed.push_back(ref->formID);
		return RE::BSContainer::ForEachResult::kContinue;
	};

	const bool recover = events.needsRecovery();
	if (reset.exchange(false) || recover || (wasInterior && !cell->IsInteriorCell()))
	{
		tracked.clear();
		tes->ForEachReference(collect);
	}
	else if (cell->formID != lastCell)
	{
		// Teleports can reuse references without object-load events.
		if (cell->IsInteriorCell())
			tracked.clear();
		cell->ForEachReference(collect);
	}
	lastCell = cell->formID;
	wasInterior = cell->IsInteriorCell();

	const auto index = [&](RE::FormID id) {
		if (const auto ref = resolve(id); ref && m_constTranslation.contains(Utils::getSourceFormID(ref)))
			tracked.track(id, ref->GetBaseObject()->formID);
	};
	for (const auto id : seed)
		index(id);

	Refresh::Change change{};
	while (events.pop(change))
	{
		tracked.erase(change.id);
		if (change.loaded)
			index(change.id);
	}

	RE::FormID cursor{}, id{};
	while (tracked.next(cursor, id))
	{
		auto ref = resolve(id);
		if (ref && ref->GetBaseObject()->formID == cursor)
			updateConditions(ref);
		else
			tracked.erase(id);
	}
}
