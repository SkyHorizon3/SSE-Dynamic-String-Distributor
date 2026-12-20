#include "Shared.h"

TranslationType getTranslationType(std::string_view formType)
{
	switch (REX::STR::CONST_HASH(formType))
	{
	case "ACTI FULL"_h:
	case "ALCH FULL"_h:
	case "AMMO FULL"_h:
	case "APPA FULL"_h:
	case "ARMO FULL"_h:
	case "AVIF FULL"_h:
	case "BOOK FULL"_h:
	case "CELL FULL"_h:
	case "CONT FULL"_h:
	case "CLAS FULL"_h:
	case "DOOR FULL"_h:
	case "ENCH FULL"_h:
	case "EXPL FULL"_h:
	case "FLOR FULL"_h:
	case "FURN FULL"_h:
	case "HAZD FULL"_h:
	case "INGR FULL"_h:
	case "KEYM FULL"_h:
	case "LCTN FULL"_h:
	case "LIGH FULL"_h:
	case "MESG FULL"_h:
	case "MGEF FULL"_h:
	case "MISC FULL"_h:
	case "PERK FULL"_h:
	case "PROJ FULL"_h:
	case "QUST FULL"_h:
	case "RACE FULL"_h:
	case "SCRL FULL"_h:
	case "SHOU FULL"_h:
	case "SLGM FULL"_h:
	case "SPEL FULL"_h:
	case "TACT FULL"_h:
	case "TREE FULL"_h:
	case "WATR FULL"_h:
	case "WEAP FULL"_h:
	case "WOOP FULL"_h:
	case "WRLD FULL"_h:
	case "NPC_ FULL"_h:
	{
		return TranslationType::kFullName;
	}
	case "LSCR DESC"_h:
	{
		return TranslationType::kLoadScreenDescription;
	}
	case "MGEF DNAM"_h:
	{
		return TranslationType::kMagicDescription;
	}
	case "NPC_ SHRT"_h:
	{
		return TranslationType::kShortName;
	}
	case "REGN RDMP"_h:
	{
		return TranslationType::kRegion;
	}
	case "WOOP TNAM"_h:
	{
		return TranslationType::kWordOfPower;
	}
	case "MESG ITXT"_h:
	{
		return TranslationType::kButtonText1;
	}
	case "PERK EPF2"_h:
	{
		return TranslationType::kButtonText2;
	}
	case "QUST NNAM"_h:
	{
		return TranslationType::kQuestObjective;
	}
	case "PERK EPFD"_h:
	{
		return TranslationType::kPerkVerb;
	}
	case "ACTI RNAM"_h:
	case "FLOR RNAM"_h:
	{
		return TranslationType::kActivationText;
	}
	case "DIAL FULL"_h:
	case "INFO RNAM"_h:
	case "AMMO DESC"_h:
	case "ARMO DESC"_h:
	case "AVIF DESC"_h:
	case "BOOK DESC"_h:
	case "MESG DESC"_h:
	case "PERK DESC"_h:
	case "RACE DESC"_h:
	case "SCRL DESC"_h:
	case "SHOU DESC"_h:
	case "SPEL DESC"_h:
	case "WEAP DESC"_h:
	{
		return TranslationType::kRuntime1;
	}
	case "GMST DATA"_h:
	{
		return TranslationType::kGameSetting;
	}
	case "REFR FULL"_h:
	{
		return TranslationType::kReference;
	}
	case "QUST CNAM"_h:
	{
		return TranslationType::kRuntimeLegacy;
	}
	case "BOOK CNAM"_h:
	{
		return TranslationType::kRuntime2;
	}
	case "INFO NAM1"_h:
	{
		return TranslationType::kRuntimeIndex;
	}
	default:
	{
		return TranslationType::kUnknown;
	}
	}
}

bool isIndexRequired(TranslationType type)
{
	switch (type)
	{
	case TranslationType::kQuestObjective:
	case TranslationType::kButtonText1:
	case TranslationType::kButtonText2:
	case TranslationType::kPerkVerb:
	case TranslationType::kRuntimeIndex:
	case TranslationType::kRuntimeLegacy:
		return true;
	default:
		return false;
	}
}

std::tuple<const char*, bool> ConditionData::decideText(RE::TESObjectREFR* ref, const char* currentText, const char* replacerText)
{
	if (!conditions)
		return { replacerText, false };

	const bool conditionTrue = ref && conditions->IsTrue(ref, ref);
	if (conditionTrue)
	{
		bool updateInterface = false;
		if (!lastConditionState)
		{
			originalText = currentText;
			updateInterface = true;
		}

		lastConditionState = true;
		return { replacerText, updateInterface };
	}

	if (lastConditionState)
	{
		lastConditionState = false;
		return { originalText.c_str() , true };
	}

	if (!originalText.empty())
	{
		originalText.clear();
	}
	return { nullptr, false };
}

ConstData::ConstData(const TranslationType type, ParseData&& entry, std::shared_ptr<RE::TESCondition> conditions) : translationType(type)
{
	switch (type)
	{
	case TranslationType::kGameSetting: // add to const translation (editorID is needed)
	{
		replacerText = std::move(entry.string);
		editor_id = std::move(entry.editor_id);
	}
	break;
	case TranslationType::kFullName:
	case TranslationType::kLoadScreenDescription:
	case TranslationType::kMagicDescription:
	case TranslationType::kShortName:
	case TranslationType::kRegion:
	case TranslationType::kWordOfPower:
	case TranslationType::kActivationText:
	case TranslationType::kReference: // add to const translation (no index)
	{
		replacerText = std::move(entry.string);
	}
	break;
	case TranslationType::kButtonText1:
	case TranslationType::kButtonText2:
	case TranslationType::kQuestObjective:
	case TranslationType::kPerkVerb: // add to const translation (index)
	{
		replacerText = std::move(entry.string);
		index = entry.index;
	}
	break;
	default:
	{
		translationType = TranslationType::kUnknown;
	}
	break;
	}

	data.conditions = std::move(conditions);
}

RuntimeData::RuntimeData(ParseData&& entry, std::shared_ptr<RE::TESCondition> conditions) : replacerText(std::move(entry.string))
{
	data.conditions = std::move(conditions);
}