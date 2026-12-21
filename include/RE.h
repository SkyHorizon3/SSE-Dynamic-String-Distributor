#pragma once

namespace RE
{
	[[nodiscard]] inline static RE::BSTHashMap<RE::FormID, RE::BSFixedString>& getActivateTextOverrideMap() // ACTI RNAM, FLOR RNAM
	{
		REL::Relocation<RE::BSTHashMap<RE::FormID, RE::BSFixedString>*> map{ REL::VariantID(501445, 360165, 0x1E71EA0), -0x18 }; // ptr to sentinal - offset to start of hashmap
		return *map;
	}

	RE::Setting* setStringValue(RE::Setting* setting, const char* str);
	// case sensitive BSFixedString change
	void setBSFixedString(RE::BSFixedString& str, const char* data);

	// remembers the template the NPC inherits its FULL and SHRT from
	// must run before the game copies the template data, since it can replace the template of the NPC afterwards
	void storeNPCNameTemplate(const RE::TESNPC* npc);

	RE::FormID getNPCNameSource(RE::FormID formID);

	RE::FormID getNPCNameBase(RE::TESObjectREFR* ref);

	RE::FormID getScriptBaseFormID(RE::VMHandle handle);

	RE::OBJECT_TYPE stringToObjectType(std::string_view str);
}