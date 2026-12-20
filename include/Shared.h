#pragma once

enum class TranslationType :
	std::uint8_t
{
	kFullName, // XXXX FULL
	kShortName, // NPC_ SHRT
	kWordOfPower, // WOOP TNAM
	kGameSetting, // GMST DATA
	kRegion, // REGN RDMP
	kMagicDescription, // MGEF DNAM
	kLoadScreenDescription, // LSCR DESC 
	kQuestObjective, // QUST NNAM
	kButtonText1, // MESG ITXT
	kButtonText2, // PERK EPF2
	kActivationText, // ACTI RNAM, FLOR RNAM
	kReference, // REFR FULL
	kPerkVerb, // PERK EPFD
	kRuntime1, // XXXX DESC, DIAL FULL, INFO RNAM
	kRuntime2, // BOOK CNAM
	kRuntimeIndex, // INFO NAM1
	kRuntimeLegacy, // QUST CNAM

	kUnknown
};

TranslationType getTranslationType(std::string_view formType);
bool isIndexRequired(TranslationType type);

struct ParseData
{
	std::string form_id;
	std::string type;
	std::string string;
	std::optional<std::string> original;
	std::optional<std::uint32_t> index;
	std::optional<std::string> editor_id;
	std::optional<std::vector<std::string>> conditions;
	glz::raw_json_view vmad{};
};

struct ConditionData
{
	std::tuple<const char*, bool> decideText(RE::TESObjectREFR* ref, const char* currentText, const char* replacerText);

	std::string originalText;
	std::shared_ptr<RE::TESCondition> conditions;
	bool lastConditionState{ false };
};

struct ConstData
{
	explicit ConstData(const TranslationType type, const ParseData& entry, std::shared_ptr<RE::TESCondition> conditions);
	inline std::tuple<const char*, bool> decideText(RE::TESObjectREFR* ref, std::string_view origStr, std::string_view replaceStr)
	{
		return data.decideText(ref, origStr.data(), replaceStr.data());
	}

	TranslationType translationType;
	std::string replacerText;
	std::optional<std::uint32_t> index;
	std::optional<std::string> editor_id;
	ConditionData data;
};

struct RuntimeData
{
	explicit RuntimeData(const ParseData& entry, std::shared_ptr<RE::TESCondition> conditions);
	inline std::tuple<const char*, bool> decideText(RE::TESObjectREFR* ref, std::string_view origStr, std::string_view replaceStr)
	{
		return data.decideText(ref, origStr.data(), replaceStr.data());
	}

	std::string replacerText;
	ConditionData data;
};