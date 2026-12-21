#include "Manager.h"
#include "Utils.h"
#include "StrHelper.h"
#include "ConditionParser.h"

void Manager::LoadINI()
{
	const auto path = std::format("Data/SKSE/Plugins/{}.ini", Plugin::NAME);

	CSimpleIniA ini;
	ini.SetUnicode();
	ini.LoadFile(path.c_str());

	constexpr const char* sectionGeneral = "General";
	m_enablePlayerRef = ini.GetBoolValue(sectionGeneral, "bEnablePlayerRef");
	m_updateInterval = static_cast<float>(ini.GetDoubleValue(sectionGeneral, "fUpdateInterval", m_updateInterval));

	constexpr const char* sectionDebug = "Debug";
	m_debugLog = ini.GetBoolValue(sectionDebug, "bEnableDebugLog");
	m_debugInfo = ini.GetBoolValue(sectionDebug, "bEnableDebugInfo");
}

void Manager::enumerateLoadOrder()
{
	const auto handler = RE::TESDataHandler::GetSingleton();
	if (!handler)
		return;

	std::uint32_t index = 0;
	auto& files = handler->files;

	m_loadOrder.reserve(files.size() + 1);
	for (const auto& file : files)
	{
		if (file && file->compileIndex != 0xFF) // only the files that are truely active
		{
			m_loadOrder.emplace(file->GetFilename(), std::pair{ file, index++ });
		}
	}

	m_loadOrder.emplace("overwrite", std::pair{ nullptr, index });
}

std::vector<std::string> Manager::processFolders()
{
	std::vector<std::string> folders{};

	if (!std::filesystem::exists(DSD_PATH))
		return folders;

	for (const auto& entry : std::filesystem::directory_iterator(DSD_PATH))
	{
		if (!entry.is_directory())
			continue;

		const auto folderName = entry.path().filename().string();
		if (!m_loadOrder.contains(folderName))
		{
			REX::DEBUG("Ignoring plugin {} since it was not found in the load order!", folderName);
			continue;
		}

		folders.emplace_back(folderName);
	}

	std::ranges::sort(folders.begin(), folders.end(), [&](const std::string& a, const std::string& b)
		{
			const auto itA = m_loadOrder.find(a);
			const auto itB = m_loadOrder.find(b);

			// reverse order smallest index at the end
			return itA->second.second > itB->second.second;
		});

	return folders;
}

std::vector<std::string> Manager::processFiles(const std::string_view folder)
{
	std::vector<std::string> files{};

	const auto folderPath = std::filesystem::path{ DSD_PATH } / folder;
	if (!std::filesystem::exists(folderPath))
		return files;

	for (const auto& entry : std::filesystem::directory_iterator(folderPath))
	{
		if (entry.is_regular_file())
		{
			const auto ext = REX::STR::TO_LOWER(entry.path().extension().string());
			if (ext == ".json")
			{
				files.emplace_back(entry.path().string());
			}
		}
	}

	// reverse order Z first, A last (case insensitive)
	std::ranges::sort(files.begin(), files.end(), [](const std::string& a, const std::string& b)
		{
			return _stricmp(a.c_str(), b.c_str()) > 0;
		});
	return files;
}

std::tuple<RE::FormID, RE::TESFile*> Manager::extractFormIDAndPlugin(const std::string& formIDEntry, const std::string& file)
{
	const auto split = REX::STR::SPLIT(formIDEntry, "|");
	if (split.size() != 2)
	{
		REX::ERROR("Failed to extract formID \"{}\" out of file {}", formIDEntry, file);
		return { 0, nullptr };
	}

	RE::FormID formID = Utils::convertToFormID(split[0]);
	std::string plugin = split[1];
	if (formID == 0 || plugin.empty())
	{
		REX::ERROR("Failed to extract formID \"{}\" out of file {}", formIDEntry, file);
		return { 0, nullptr };
	}

	if (g_mergeMapperInterface)
	{
		auto mergeForm = g_mergeMapperInterface->GetNewFormID(plugin.c_str(), formID);
		plugin = mergeForm.first;
		formID = mergeForm.second;
	}

	const auto it = m_loadOrder.find(plugin);
	if (it != m_loadOrder.end())
	{
		return { formID, it->second.first };
	}

	return { 0, nullptr };
}

void Manager::processEntry(ParseData& entry, const std::string& file)
{
	const auto [rawFormID, plugin] = extractFormIDAndPlugin(entry.form_id, file);
	if (rawFormID == 0 || !plugin)
		return;

	const auto type = getTranslationType(entry.type);
	if (type == TranslationType::kUnknown)
	{
		REX::DEBUG("File {} contains unknown or not visible type: {}", file, entry.type);
		return;
	}

	// deprecated format
	const bool useOriginal = type == TranslationType::kRuntimeLegacy && entry.original.has_value();
	if (!isIndexRequired(type))
	{
		entry.index.reset(); // some jsons have one anyway, would break the duplicate check
	}
	else if (!entry.index.has_value() && !useOriginal)
	{
		REX::ERROR("Skipping entry {} {} without index in file {}", entry.type, entry.form_id, file);
		return;
	}

	const bool hasConditions = entry.conditions && !entry.conditions->empty();
	if (type == TranslationType::kScriptProperty && (!entry.vmad || !entry.original || entry.string.empty() || hasConditions)) // only set once, so no conditions
	{
		REX::ERROR("Skipping entry {} {} in file {}, it needs vmad, original and string and can't have conditions", entry.type, entry.form_id, file);
		return;
	}

	std::shared_ptr<RE::TESCondition> conditions; // stays nullptr if the entry has no conditions
	if (hasConditions && !ConditionParser::BuildCondition(conditions, *entry.conditions))
	{
		REX::ERROR("Skipping entry {} {} with invalid conditions in file {}", entry.type, entry.form_id, file);
		return;
	}

	const auto formID = Utils::getRuntimeFormID(plugin, rawFormID);
	if (m_debugInfo)
	{
		entry.string.insert(0, std::format("Debug Info: {:08X}|{}| ", formID, plugin->GetFilename()));
	}

	switch (type)
	{
	case TranslationType::kRuntime1:
		m_runtimeMap1.try_emplace(formID, std::move(entry), std::move(conditions));
		break;
	case TranslationType::kRuntime2:
	case TranslationType::kRuntimeIndex:
	case TranslationType::kRuntimeLegacy:
		if (useOriginal)
		{
			m_legacyMap.try_emplace(*entry.original, std::move(entry), std::move(conditions));
		}
		else
		{
			m_runtimeMap2.try_emplace(Utils::packU32(entry.index.value_or(0), formID), std::move(entry), std::move(conditions));
		}
		break;
	case TranslationType::kScriptProperty:
		m_scriptMap[formID].emplace_back(std::move(*entry.vmad), std::move(*entry.original), std::move(entry.string));
		break;
	default:
		if (!constTranslationContains(formID, type, entry.index))
		{
			m_constTranslation.emplace(formID, ConstData{ type, std::move(entry), std::move(conditions) });
		}
		break;
	}
}

bool Manager::constTranslationContains(const RE::FormID formID, const TranslationType type, const std::optional<std::uint32_t> index) const
{
	const auto [begin, end] = m_constTranslation.equal_range(formID);
	return std::any_of(begin, end, [&](const auto& pair) {
		const auto& data = pair.second;
		return data.translationType == type && data.index == index;
		});
}

const char* Manager::getTranslation(const RE::FormID formID, const std::uint32_t index, const TranslationType type, RE::TESObjectREFR* ref, std::string_view originalText)
{
	const auto find = [](auto& map, const auto& key) -> TranslationData*
		{
			const auto it = map.find(key);
			return it != map.end() ? &it->second : nullptr;
		};

	TranslationData* entry = nullptr;
	switch (type)
	{
	case TranslationType::kRuntime1:
		entry = find(m_runtimeMap1, formID);
		break;
	case TranslationType::kRuntimeLegacy:
		entry = find(m_legacyMap, originalText);
		if (entry) // always has priority, even if the condition is false
			break;
		[[fallthrough]];
	case TranslationType::kRuntime2:
	case TranslationType::kRuntimeIndex:
		entry = find(m_runtimeMap2, Utils::packU32(index, formID));
		break;
	default:
		break;
	}

	if (!entry)
		return nullptr;

	const auto [str, update] = entry->decideText(ref, originalText);
	return str;
}

void Manager::parseTranslationFiles()
{
	REX::FTimer timer;
	timer.Start();

	m_constTranslation.clear();
	m_conditionalSources.clear();
	m_hasConditionalNPCs = false;
	m_runtimeMap1.clear();
	m_runtimeMap2.clear();
	m_legacyMap.clear();
	m_scriptMap.clear();

	enumerateLoadOrder();

	const auto folders = processFolders();
	for (const auto& folder : folders)
	{
		const auto files = processFiles(folder);
		for (const auto& file : files)
		{
			std::string buffer;
			std::vector<ParseData> jsonData;

			auto err = glz::read_file_json < glz::opts{ .error_on_unknown_keys = false } > (jsonData, file, buffer);
			if (err)
			{
				const auto errStr = glz::format_error(err, buffer);
				REX::ERROR("Error parsing file: {} - Error: {}", file, errStr);
				continue;
			}

			for (auto& entry : std::views::reverse(jsonData))
			{
				processEntry(entry, file);
			}
		}
	}

	m_loadOrder.clear();

	timer.Stop();
	REX::DEBUG("{} done! Time taken: {}", __FUNCTION__, timer.GetDurationString_ms());
}

void Manager::setConstString(RE::TESForm* form, ConstData& entry, RE::TESObjectREFR* ref)
{
	switch (entry.translationType)
	{
	case TranslationType::kFullName: // ref
	{
		const auto OrigString = StrHelper::castOrReport<RE::TESFullName>(form);
		if (!OrigString)
			return;

		auto [str, update] = entry.decideText(ref, OrigString->GetFullName());
		if (update)
		{
			REX::DEBUG("Changing name of {:08X} from \"{}\" to \"{}\" - Source: {:08X}", ref->formID, OrigString->GetFullName(), str, Utils::getSourceFormID(ref));
		}
		StrHelper::fixedStringChange(OrigString->fullName, str, update);
	}
	break;
	case TranslationType::kLoadScreenDescription: // player
	{
		auto loadScreen = StrHelper::castOrReport<RE::TESLoadScreen>(form);
		if (!loadScreen)
			return;

		StrHelper::fixedStringChange(loadScreen->loadingText, entry.replacerText.c_str(), false);
	}
	break;
	case TranslationType::kMagicDescription: // ref? Not sure
	{
		auto effect = StrHelper::castOrReport<RE::EffectSetting>(form);
		if (!effect)
			return;

		StrHelper::fixedStringChange(effect->magicItemDescription, entry.replacerText.c_str(), false);
	}
	break;
	case TranslationType::kShortName:
	{
		auto npc = StrHelper::castOrReport<RE::TESNPC>(form);
		if (!npc)
			return;

		auto [str, update] = entry.decideText(ref, npc->shortName);
		StrHelper::fixedStringChange(npc->shortName, str, update);
	}
	break;
	case TranslationType::kRegion: // player?
	{
		StrHelper::setRegionDataStrings(form, entry);
	}
	break;
	case TranslationType::kWordOfPower: // player???
	{
		auto word = StrHelper::castOrReport<RE::TESWordOfPower>(form);
		if (!word)
			return;

		StrHelper::fixedStringChange(word->translation, entry.replacerText.c_str(), false);
	}
	break;
	case TranslationType::kButtonText1: // player
	{
		StrHelper::setMessageBoxButtonStrings(form, entry);
	}
	break;
	case TranslationType::kButtonText2: // player
	{
		StrHelper::setPerkMessageBoxButtonStrings(form, entry);
	}
	break;
	case TranslationType::kQuestObjective:
	{
		StrHelper::setQuestObjectiveStrings(form, entry);
	}
	break;
	case TranslationType::kPerkVerb:
	{
		StrHelper::setEntryPointStrings(form, entry);
	}
	break;
	case TranslationType::kActivationText:
	{
		StrHelper::setActivateOverrideStrings(form, entry, ref);
	}
	break;
	case TranslationType::kReference: // ref
	{
		StrHelper::setReferenceStrings(form, entry);
	}
	break;
	case TranslationType::kGameSetting: // no formID needed // player
	{
		StrHelper::setGameSettingString(entry);
	}
	break;
	default:
		std::unreachable();
	}
}

void Manager::runConstTranslation()
{
	REX::FTimer timer;
	timer.Start();

	RE::TESForm* form = nullptr;
	for (auto& [runtimeFormID, entry] : m_constTranslation)
	{
		form = nullptr;
		if (entry.translationType != TranslationType::kGameSetting)
		{
			form = RE::TESForm::LookupByID(runtimeFormID);
			if (!form)
			{
				REX::ERROR("Couldn't find formID {:08X}!", runtimeFormID);
				continue;
			}
			if (entry.conditions && !isPlayer(runtimeFormID) &&
				form->Is(RE::FormType::Activator, RE::FormType::Flora, RE::FormType::NPC))
			{
				m_conditionalSources.insert(runtimeFormID);
				if (form->Is(RE::FormType::NPC))
					m_hasConditionalNPCs = true;
			}

			// skip NPCs that inherit their name, they already got the entries of the source
			if (isPlayer(runtimeFormID) || RE::getNPCNameSource(runtimeFormID) != runtimeFormID)
				continue;
		}

		setConstString(form, entry, nullptr);
	}

	timer.Stop();
	REX::DEBUG("{} done! Time taken: {}", __FUNCTION__, timer.GetDurationString_ms());
}

void Manager::reloadConstTranslation(RE::TESForm* form, RE::TESObjectREFR* ref)
{
	// NPCs can inherit their name, then the entries belong to a different form than the one we need to change
	const auto source = ref ? Utils::getSourceFormID(ref) : RE::getNPCNameSource(form->formID);
	if (source == 0 || isPlayer(source))
		return;

	const auto [begin, end] = m_constTranslation.equal_range(source);
	for (auto it = begin; it != end; ++it)
	{
		setConstString(form, it->second, ref);
	}
}

void Manager::translateScriptProperties(const RE::BSScript::Object& script, ScriptValues& values) const
{
	if (m_scriptMap.empty() || values.empty())
		return;

	const auto translate = [&](const RE::FormID formID)
		{
			const auto it = m_scriptMap.find(formID);
			if (it == m_scriptMap.end())
				return;

			for (const auto& entry : it->second)
			{
				if (!REX::STR::IEQUALS(entry.target.script, script.GetTypeInfo()->GetName()))
					continue;

				const auto value = values.find(RE::BSFixedString(entry.target.property.c_str())); // case insensitive
				if (value == values.end() || !value->second.IsString() || !REX::STR::IEQUALS(value->second.GetString(), entry.originalText))
					continue;

				REX::DEBUG("Changing script property {}.{} of {:08X} from \"{}\" to \"{}\"", entry.target.script, entry.target.property, formID, value->second.GetString(), entry.replacerText);
				value->second.SetString(entry.replacerText);
			}
		};

	const auto handle = script.GetHandle();
	translate(static_cast<RE::FormID>(handle)); // the lower half is always the formID
	translate(RE::getScriptBaseFormID(handle));
}

bool Manager::supportsConditions(const RE::TESObjectREFR* ref)
{
	const auto base = ref ? ref->GetBaseObject() : nullptr;
	if (!base)
		return false;

	switch (base->GetFormType())
	{
	case RE::FormType::Activator:
	case RE::FormType::Flora:
	case RE::FormType::NPC:
		return true;
	default:
		return false;
	}
}

void Manager::updateConditions(RE::TESObjectREFR* ref)
{
	if (const auto base = ref->GetBaseObject())
	{
		reloadConstTranslation(base, ref);
	}
}

bool Manager::isPlayer(const RE::FormID formID) const
{
	return (formID == 0x7 || formID == 0x14) && !m_enablePlayerRef;
}