#include "Shared.h"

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

ConstData::ConstData(const TranslationType type, const ParseData& entry, std::shared_ptr<RE::TESCondition> conditions) : translationType(type)
{
	switch (type)
	{
	case TranslationType::kGameSetting: // add to const translation (editorID is needed)
	{
		replacerText = entry.string;
		editor_id = entry.editor_id;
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
		replacerText = entry.string;
	}
	break;
	case TranslationType::kButtonText1:
	case TranslationType::kButtonText2:
	case TranslationType::kQuestObjective:
	case TranslationType::kPerkVerb: // add to const translation (index)
	{
		replacerText = entry.string;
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

RuntimeData::RuntimeData(const ParseData& entry, std::shared_ptr<RE::TESCondition> conditions) : replacerText(entry.string)
{
	data.conditions = std::move(conditions);
}