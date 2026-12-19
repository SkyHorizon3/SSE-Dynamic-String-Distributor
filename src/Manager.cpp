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
	auto [formID, plugin] = extractFormIDAndPlugin(entry.form_id, file);
	if (formID == 0 || !plugin)
		return;

	const auto runtimeFormID = Utils::getRuntimeFormID(plugin, formID);
	if (m_debugInfo)
	{
		entry.string.insert(0, std::format("Debug Info: {:08X}|{}| ", runtimeFormID, plugin->GetFilename()));
	}

	std::shared_ptr<RE::TESCondition> conditions; // stays nullptr if the entry has no conditions
	if (entry.conditions && !entry.conditions->empty() && !ConditionParser::BuildCondition(conditions, *entry.conditions))
	{
		REX::ERROR("Skipping entry {} {} with invalid conditions in file {}", entry.type, entry.form_id, file);
		return;
	}

	const auto translationType = getTranslationType(entry.type);
	const auto addConstTranslation = [&](bool ignoreIndex) {
		if (!constTranslationContains(runtimeFormID, translationType, entry.index, ignoreIndex))
		{
			m_constTranslation.emplace(runtimeFormID, ConstData{ translationType, entry, conditions });
		}
		};
	switch (translationType)
	{
	case TranslationType::kGameSetting:
	case TranslationType::kFullName:
	case TranslationType::kLoadScreenDescription:
	case TranslationType::kMagicDescription:
	case TranslationType::kShortName:
	case TranslationType::kRegion:
	case TranslationType::kWordOfPower:
	case TranslationType::kActivationText:
	case TranslationType::kReference:
	{
		addConstTranslation(true);
	}
	break;
	case TranslationType::kButtonText1:
	case TranslationType::kButtonText2:
	case TranslationType::kQuestObjective:
	case TranslationType::kPerkVerb:
	{
		addConstTranslation(false);
	}
	break;
	case TranslationType::kRuntime1: // add to first runtime map
	{
		m_runtimeMap1.try_emplace(runtimeFormID, entry, conditions);
	}
	break;
	case TranslationType::kRuntime2: // add to second runtime map (some form types have two different string subrecords)
	{
		const auto combined = Utils::packU32(0, runtimeFormID); // don't have an index, but ensure 0 to fix wrong jsons
		m_runtimeMap2.try_emplace(combined, entry, conditions);
	}
	break;
	case TranslationType::kRuntimeIndex:
	{
		if (!entry.index.has_value())
		{
			REX::ERROR("Skipping entry {} {} without index in file {}", entry.type, entry.form_id, file);
			return;
		}

		const auto combined = Utils::packU32(*entry.index, runtimeFormID);
		m_runtimeMap2.try_emplace(combined, entry, conditions);
	}
	break;
	case TranslationType::kRuntimeLegacy: // add to legacy string key map
	{
		if (entry.original.has_value())
		{
			m_legacyMap.try_emplace(*entry.original, entry, conditions);
			return;
		}

		if (!entry.index.has_value())
		{
			REX::ERROR("Skipping entry {} {} without index in file {}", entry.type, entry.form_id, file);
			return;
		}

		const auto combined = Utils::packU32(*entry.index, runtimeFormID);
		m_runtimeMap2.try_emplace(combined, entry, conditions);
	}
	break;
	case TranslationType::kUnknown:
	{
		REX::DEBUG("File {} contains unknown or not visible type: {}", file, entry.type);
	}
	break;

	default:
		std::unreachable();
	}
}

bool Manager::constTranslationContains(const RE::FormID formID, const TranslationType type, const std::optional<std::uint32_t> index, const bool ignoreIndex) const
{
	const auto [begin, end] = m_constTranslation.equal_range(formID);
	return std::any_of(begin, end, [&](const auto& pair) {
		const auto& data = pair.second;
		return data.translationType == type &&
			(ignoreIndex || data.index == index);
		});
}

const char* Manager::getTranslation(const RE::FormID formID, const std::uint32_t index, const TranslationType type, RE::TESObjectREFR* ref, std::string_view originalText)
{
	switch (type)
	{
	case TranslationType::kRuntime1:
	{
		const auto it = m_runtimeMap1.find(formID);
		if (it != m_runtimeMap1.end())
		{
			auto& runtime = it->second;
			auto [str, update] = runtime.decideText(ref, originalText, runtime.replacerText);
			return str;
		}
	}
	break;
	case TranslationType::kRuntimeLegacy:
	{
		const auto itL = m_legacyMap.find(originalText);
		if (itL != m_legacyMap.end())
		{
			auto& runtime = itL->second;
			auto [str, update] = runtime.decideText(ref, originalText, runtime.replacerText);
			return str;
		}
	}
	[[fallthrough]];
	case TranslationType::kRuntime2:
	case TranslationType::kRuntimeIndex:
	{
		const auto combined = Utils::packU32(index, formID);
		const auto it = m_runtimeMap2.find(combined);
		if (it != m_runtimeMap2.end())
		{
			auto& runtime = it->second;
			auto [str, update] = runtime.decideText(ref, originalText, runtime.replacerText);
			return str;
		}
	}
	break;
	default:
		break;
	}

	return nullptr;
}

void Manager::parseTranslationFiles()
{
	REX::FTimer timer;
	timer.Start();

	m_constTranslation.clear();
	m_runtimeMap1.clear();
	m_runtimeMap2.clear();
	m_legacyMap.clear();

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
		const auto OrigString = form->As<RE::TESFullName>();
		if (!OrigString)
		{
			StrHelper::report(form);
			return;
		}

		auto [str, update] = entry.decideText(ref, OrigString->GetFullName(), entry.replacerText);
		StrHelper::fixedStringChange(OrigString->fullName, str, update);
	}
	break;
	case TranslationType::kLoadScreenDescription: // player
	{
		auto loadScreen = form->As<RE::TESLoadScreen>();
		if (!loadScreen)
		{
			StrHelper::report(form);
			return;
		}

		StrHelper::fixedStringChange(loadScreen->loadingText, entry.replacerText.c_str(), false);
	}
	break;
	case TranslationType::kMagicDescription: // ref? Not sure
	{
		auto effect = form->As<RE::EffectSetting>();
		if (!effect)
		{
			StrHelper::report(form);
			return;
		}

		StrHelper::fixedStringChange(effect->magicItemDescription, entry.replacerText.c_str(), false);
	}
	break;
	case TranslationType::kShortName:
	{
		auto npc = form->As<RE::TESNPC>();
		if (!npc)
		{
			StrHelper::report(form);
			return;
		}

		auto [str, update] = entry.decideText(ref, npc->shortName, entry.replacerText);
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
		auto word = form->As<RE::TESWordOfPower>();
		if (!word)
		{
			StrHelper::report(form);
			return;
		}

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
			if (isPlayer(form))
				continue;
		}

		setConstString(form, entry, nullptr);
	}

	timer.Stop();
	REX::DEBUG("{} done! Time taken: {}", __FUNCTION__, timer.GetDurationString_ms());
}

void Manager::reloadConstTranslation(RE::TESForm* form, RE::TESObjectREFR* ref)
{
	if (isPlayer(form))
		return;

	auto range = m_constTranslation.equal_range(form->formID);
	auto realForm = form;

	// NPCs need special treatment since we need to get to the fullname base.
	// Note that we're updating NPC forms that may have been reconstructed, too.
	if (ref && form->Is(RE::FormType::NPC))
	{
		realForm = ref->GetBaseObject(); // the form we need to change the fullname on
		if (range.first == range.second)
		{
			if (auto base = form->As<RE::TESActorBase>())
			{
				if (auto baseTemplate = base->baseTemplateForm)
				{
					// the actual template record that contains the fullname and therefore is in the jsons
					range = m_constTranslation.equal_range(baseTemplate->formID);
				}
			}
		}
	}

	for (auto it = range.first; it != range.second; ++it)
	{
		setConstString(realForm, it->second, ref);
	}
}

void Manager::updateConditions(RE::TESObjectREFR* ref)
{
	auto base = Utils::getBaseObject(ref);
	if (!base)
		return;

	switch (base->GetFormType())
	{
	case RE::FormType::Activator:
	case RE::FormType::Flora:
	case RE::FormType::NPC:
	{
		reloadConstTranslation(base, ref);
	}
	break;
	default:
		break;
	}
}

bool Manager::isPlayer(const RE::TESForm* const form) const
{
	return (form->IsPlayer() || form->IsPlayerRef()) && !m_enablePlayerRef;
}