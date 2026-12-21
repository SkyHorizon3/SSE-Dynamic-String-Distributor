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
	kScriptProperty, // VMAD

	kUnknown
};

TranslationType getTranslationType(std::string_view formType);
bool isIndexRequired(TranslationType type);

struct ScriptProperty
{
	std::string script;
	std::string property;
};

struct ParseData
{
	std::string form_id;
	std::string type;
	std::string string;
	std::optional<std::string> original;
	std::optional<std::uint32_t> index;
	std::optional<std::string> editor_id;
	std::optional<std::vector<std::string>> conditions;
	std::optional<ScriptProperty> vmad;
};

struct TranslationData
{
	explicit TranslationData(ParseData&& entry, std::shared_ptr<RE::TESCondition> conditions);
	std::tuple<const char*, bool> decideText(RE::TESObjectREFR* ref, std::string_view currentText);

	std::string replacerText;
	std::optional<std::string> originalText;
	std::shared_ptr<RE::TESCondition> conditions;
};

struct ConstData : TranslationData
{
	explicit ConstData(const TranslationType type, ParseData&& entry, std::shared_ptr<RE::TESCondition> conditions);

	TranslationType translationType;
	std::optional<std::uint32_t> index;
	std::optional<std::string> editor_id; // only set for GMST DATA
};

struct ScriptData
{
	ScriptProperty target;
	std::string originalText;
	std::string replacerText;
};

using ScriptValues = RE::BSTScrapHashMap<RE::BSFixedString, RE::BSScript::Variable>;