#include "Manager.h"
#include "TranslationFiles.h"
#include "Utils.h"
#include "StrHelper.h"

void Manager::LoadINI()
{
	const auto path = std::format("Data/SKSE/Plugins/{}.ini", Plugin::NAME);

	CSimpleIniA ini;
	ini.SetUnicode();
	ini.LoadFile(path.c_str());

	constexpr const char* sectionGeneral = "General";
	m_enablePlayerRef = ini.GetBoolValue(sectionGeneral, "bEnablePlayerRef");
	m_updateInterval = std::max(0.0f, static_cast<float>(ini.GetDoubleValue(sectionGeneral, "fUpdateInterval")));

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
			SKSE::log::debug("Ignoring plugin {} since it was not found in the load order!", folderName);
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

std::tuple<RE::FormID, RE::TESFile*> Manager::extractFormIDAndPlugin(const std::string& formIDEntry, const std::string& file)
{
	const auto split = string::split(formIDEntry, "|");
	if (split.size() != 2)
	{
		SKSE::log::error("Failed to extract formID \"{}\" out of file {}", formIDEntry, file);
		return { 0, nullptr };
	}

	RE::FormID formID = TranslationSets::localID(split[0], true);
	std::string plugin = split[1];
	if (formID == 0 || plugin.empty())
	{
		SKSE::log::error("Failed to extract formID \"{}\" out of file {}", formIDEntry, file);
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

TranslationType Manager::getTranslationType(std::string_view formType)
{
	switch (string::const_hash(formType))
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
	case "INFO RNAM"_h:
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

void Manager::processEntry(ParseData& entry, const std::string& file)
{
	auto [formID, plugin] = extractFormIDAndPlugin(entry.form_id, file);
	if (formID == 0 || !plugin)
		return;

	if (!TranslationSets::fits(formID, plugin->IsLight()))
	{
		SKSE::log::warn("Skipping out-of-range FormID {} in {}", entry.form_id, file);
		return;
	}

	const auto runtimeFormID = Utils::getRuntimeFormID(plugin, formID);
	if (m_debugInfo)
	{
		entry.string.insert(0, std::format("Debug Info: {:08X}|{}| ", runtimeFormID, plugin->GetFilename()));
	}

	const auto translationType = getTranslationType(entry.type);
	const auto addConstTranslation = [&](bool ignoreIndex) {
		if (!constTranslationContains(runtimeFormID, translationType, entry.index, ignoreIndex))
		{
			m_constTranslation.emplace(runtimeFormID, ConstData{ translationType, entry });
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
		m_runtimeMap1.try_emplace(runtimeFormID, entry);
	}
	break;
	case TranslationType::kRuntime2: // add to second runtime map (some form types have two different string subrecords)
	{
		const auto combined = Utils::packU32(0, runtimeFormID); // don't have an index, but ensure 0 to fix wrong jsons
		m_runtimeMap2.try_emplace(combined, entry);
	}
	break;
	case TranslationType::kRuntimeIndex:
	{
		const auto index = entry.index.has_value() ? *entry.index : 0;
		const auto combined = Utils::packU32(index, runtimeFormID);
		m_runtimeMap2.try_emplace(combined, entry);
	}
	break;
	case TranslationType::kRuntimeLegacy: // add to legacy string key map
	{
		if (entry.original.has_value())
		{
			m_legacyMap.try_emplace(*entry.original, entry);
			return;
		}

		const auto index = entry.index.has_value() ? *entry.index : 0;
		const auto combined = Utils::packU32(index, runtimeFormID);
		m_runtimeMap2.try_emplace(combined, entry);
	}
	break;
	case TranslationType::kUnknown:
	{
		SKSE::log::debug("File {} contains unknown or not visible type: {}", file, entry.type);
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
	clib_util::Timer timer;
	timer.start();

	m_constTranslation.clear();
	m_runtimeMap1.clear();
	m_runtimeMap2.clear();
	m_legacyMap.clear();

	enumerateLoadOrder();

	const auto ini = RE::INISettingCollection::GetSingleton();
	const auto setting = ini ? ini->GetSetting("sLanguage:General") : nullptr;
	const auto language = TranslationFiles::normalizeLanguage(
		setting && setting->GetType() == RE::Setting::Type::kString && setting->data.s ? setting->data.s : "");
	if (language.empty())
		SKSE::log::warn("Missing or invalid sLanguage:General. Loading common translations only.");
	else
		SKSE::log::info("Translation language: {}", language);

	SKSE::log::info("Translation sets: full/light");
	const auto folders = processFolders();
	for (const auto& folder : folders)
	{
		const auto files = TranslationFiles::collect(std::filesystem::path{ DSD_PATH } / folder, language);
		for (const auto& file : files)
		{
			std::string buffer;
			std::vector<ParseData> jsonData;

			auto err = glz::read_file_json<TranslationSets::options> (jsonData, file, buffer);
			if (err)
			{
				const auto errStr = glz::format_error(err, buffer);
				SKSE::log::error("Error parsing file: {} - Error: {}", file, errStr);
				continue;
			}

			TranslationSets::dispatch(jsonData,
				[this](const std::string& name) -> std::optional<bool> {
					const auto it = m_loadOrder.find(name);
					if (it == m_loadOrder.end() || !it->second.first)
						return std::nullopt;
					return it->second.first->IsLight();
				},
				[this, &file](ParseData& entry) { processEntry(entry, file); },
				[&file](std::string_view problem) { SKSE::log::warn("{} in {}", problem, file); });
		}
	}

	m_loadOrder.clear();

	timer.stop();
	const auto duration = timer.duration();
	SKSE::log::debug("{} done! Time taken: {}", __FUNCTION__, duration);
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
	clib_util::Timer timer;
	timer.start();

	RE::TESForm* form = nullptr;
	for (auto& [runtimeFormID, entry] : m_constTranslation)
	{
		form = nullptr;
		if (entry.translationType != TranslationType::kGameSetting)
		{
			form = RE::TESForm::LookupByID(runtimeFormID);
			if (!form)
			{
				SKSE::log::error("Couldn't find formID {:08X}!", runtimeFormID);
				continue;
			}
			if (isPlayer(form))
				continue;
		}

		setConstString(form, entry, nullptr);
	}

	timer.stop();
	const auto duration = timer.duration();
	SKSE::log::debug("{} done! Time taken: {}", __FUNCTION__, duration);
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