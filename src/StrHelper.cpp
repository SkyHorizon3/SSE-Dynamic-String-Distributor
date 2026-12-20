#include "StrHelper.h"
#include "Utils.h"

namespace StrHelper
{
	static void updateCrosshairs(bool* pendingCrosshair)
	{
		if (pendingCrosshair)
			*pendingCrosshair = true;
		else if (const auto pl = RE::PlayerCharacter::GetSingleton())
		{
			// the game updates the crosshair text once in the next player update, no matter how often we set this
			pl->GetPlayerFlags().shouldUpdateCrosshair = true;
		}
	}

	void fixedStringChange(RE::BSFixedString& to, const char* str, bool update, bool* pendingCrosshair)
	{
		if (!str)
			return;

		const bool isEmpty = str[0] == '\0';
		RE::setBSFixedString(to, isEmpty ? EMPTY : str);

		if (update)
		{
			updateCrosshairs(pendingCrosshair);
		}
	}

	void report(const RE::TESForm* const form)
	{
		const auto formtype = RE::FormTypeToString(form->GetFormType());
		const auto modname = Utils::getModName(form);
		REX::ERROR("Tried to cast {:08X} to an invalid form type - Actual Formtype: {} - Plugin: {}", form->formID, formtype, modname);
	}

	void setGameSettingString(const ConstData& entry) // GMST DATA
	{
		const auto& name = entry.editor_id;
		const auto& newString = entry.replacerText;
		if (!name.has_value())
		{
			REX::ERROR("Couldn't inject string \"{}\"! The editorID is missing!", newString);
			return;
		}

		const auto& settingStr = name.value();
		const auto setting = RE::GameSettingCollection::GetSingleton()->GetSetting(settingStr.c_str());
		if (!setting)
		{
			REX::DEBUG("Failed to set GameSetting string for {}.", settingStr);
			return;
		}

		if (setting->GetType() == RE::Setting::Type::kString)
		{
			RE::setStringValue(setting, newString.c_str());
		}
	}

	void setMessageBoxButtonStrings(RE::TESForm* form, const ConstData& entry) //MESG ITXT
	{
		const auto index = *entry.index;
		const auto& newString = entry.replacerText;
		const auto message = castOrReport<RE::BGSMessage>(form);
		if (!message)
			return;

		std::uint32_t pos = 0;
		for (const auto& button : message->menuButtons)
		{
			if (button && pos == index)
			{
				fixedStringChange(button->text, newString.c_str(), false);
			}

			pos++;
		}
	}

	void setPerkMessageBoxButtonStrings(RE::TESForm* form, const ConstData& entry)  //PERK EPF2
	{
		const auto index = *entry.index;
		const auto& newString = entry.replacerText;
		const auto perk = castOrReport<RE::BGSPerk>(form);
		if (!perk)
			return;

		for (const auto& perkEntry : perk->perkEntries)
		{
			if (!perkEntry || perkEntry->GetType() != RE::PERK_ENTRY_TYPE::kEntryPoint)
				continue;

			const auto* entryPoint = static_cast<RE::BGSEntryPointPerkEntry*>(perkEntry);
			const auto data = entryPoint->functionData;
			if (!data || data->GetType() != RE::BGSEntryPointFunctionData::ENTRY_POINT_FUNCTION_DATA::kActivateChoice)
				continue;

			const auto func = static_cast<RE::BGSEntryPointFunctionDataActivateChoice*>(data);
			if (func->GetID() == index)
			{
				fixedStringChange(func->label, newString.c_str(), false);
			}
		}
	}

	void setRegionDataStrings(RE::TESForm* form, const ConstData& entry) //REGN RDMP
	{
		const auto regionData = form->As<RE::TESRegion>();
		const auto regionDataList = regionData ? regionData->dataList : nullptr;

		if (!regionDataList)
		{
			report(form);
			return;
		}

		for (const auto& region : regionDataList->regionDataList)
		{
			if (!region || region->GetType() != RE::TESRegionData::Type::kMap)
				continue;

			auto* mapData = static_cast<RE::TESRegionDataMap*>(region);
			fixedStringChange(mapData->mapName, entry.replacerText.c_str(), false);
		}
	}

	void setEntryPointStrings(RE::TESForm* form, const ConstData& entry) //PERK EPFD
	{
		const auto index = *entry.index;
		const auto& newString = entry.replacerText;
		const auto perk = castOrReport<RE::BGSPerk>(form);
		if (!perk)
			return;

		const std::uint32_t entryCount = perk->perkEntries.size();
		std::uint32_t textFuncFound = 0;

		for (std::int32_t i = entryCount - 1; i >= 0; --i)
		{
			const auto& perkEntry = perk->perkEntries[i];
			if (!perkEntry)
				continue;

			if (perkEntry->GetType() != RE::PERK_ENTRY_TYPE::kEntryPoint)
				continue;

			const auto* entryPoint = static_cast<RE::BGSEntryPointPerkEntry*>(perkEntry);
			const auto data = entryPoint->functionData;
			if (!data || data->GetType() != RE::BGSEntryPointFunctionData::ENTRY_POINT_FUNCTION_DATA::kText)
				continue;

			if (textFuncFound == index)
			{
				const auto func = static_cast<RE::BGSEntryPointFunctionDataText*>(data);
				fixedStringChange(func->text, newString.c_str(), false);
			}

			++textFuncFound;
		}
	}

	void setQuestObjectiveStrings(RE::TESForm* form, const ConstData& entry) //QUST NNAM
	{
		const auto index = *entry.index;
		const auto& newString = entry.replacerText;
		const auto quest = castOrReport<RE::TESQuest>(form);
		if (!quest)
			return;

		for (const auto& objective : quest->objectives)
		{
			if (objective && objective->index == index)
			{
				fixedStringChange(objective->displayText, newString.c_str(), false);
			}
		}
	}

	void setActivateOverrideStrings(RE::TESForm* form, ConstData& entry, RE::TESObjectREFR* ref, bool* pendingCrosshair)
	{
		auto& overrideMap = RE::getActivateTextOverrideMap();

		const auto it = overrideMap.find(form->formID);
		RE::BSFixedString text = it != overrideMap.end() ? it->second : RE::BSFixedString{};

		const auto [str, update] = entry.decideText(ref, text);
		if (!str)
			return;

		const auto& originalText = entry.originalText;
		if (originalText && originalText->empty() && str == originalText->c_str())
		{
			// remove ours to get the default verb back
			overrideMap.erase(form->formID);
		}
		else
		{
			fixedStringChange(text, str, false);
			overrideMap.insert_or_assign(form->formID, text);
		}

		if (update)
		{
			updateCrosshairs(pendingCrosshair);
		}
	}

	void setReferenceStrings(RE::TESForm* form, const ConstData& entry)
	{
		const auto ref = castOrReport<RE::TESObjectREFR>(form);
		if (!ref)
			return;

		const auto marker = ref->extraList.GetByType<RE::ExtraMapMarker>();
		const auto data = marker ? marker->mapData : nullptr;
		if (data)
		{
			fixedStringChange(data->locationName.fullName, entry.replacerText.c_str(), false);
		}
	}
}