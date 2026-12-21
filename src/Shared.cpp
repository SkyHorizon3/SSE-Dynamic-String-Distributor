#include "Shared.h"
#include "StrHelper.h"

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
	case "VMAD"_h:
	{
		return TranslationType::kScriptProperty;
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

TranslationData::TranslationData(ParseData&& entry, std::shared_ptr<RE::TESCondition> conditions) :
	replacerText(std::move(entry.string)), conditions(std::move(conditions))
{
}

std::tuple<const char*, bool> TranslationData::decideText(RE::TESObjectREFR* ref, std::string_view currentText)
{
	if (!conditions)
		return { replacerText.c_str(), false };

	if (!ref)
		return { nullptr, false };

	const char* replacer = replacerText.empty() ? StrHelper::EMPTY : replacerText.c_str();
	const bool isReplaced = currentText == replacer;

	if (conditions->IsTrue(ref, ref))
	{
		if (!isReplaced)
		{
			originalText = currentText;
		}
		return { replacer, !isReplaced };
	}

	// multiple forms can use the same entry, so restore every one that still has our text
	if (isReplaced && originalText)
		return { originalText->c_str(), true };

	return { nullptr, false };
}

ConstData::ConstData(const TranslationType type, ParseData&& entry, std::shared_ptr<RE::TESCondition> conditions) :
	TranslationData(std::move(entry), std::move(conditions)), translationType(type), index(entry.index)
{
	if (type == TranslationType::kGameSetting)
	{
		editor_id = std::move(entry.editor_id);
	}
}
