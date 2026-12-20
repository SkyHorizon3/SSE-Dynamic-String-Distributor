#include "Manager.h"
#include "Hooks.h"

void MessageListener(SKSE::MessagingInterface::Message* message)
{
	switch (message->type)
	{
	case SKSE::MessagingInterface::kPostPostLoad:
	{
		MergeMapperPluginAPI::GetMergeMapperInterface001();
		if (g_mergeMapperInterface)
		{
			const auto version = g_mergeMapperInterface->GetBuildNumber();
			REX::INFO("Got MergeMapper interface buildnumber {}.", version);
		}
		else
		{
			REX::INFO("MergeMapper (https://www.nexusmods.com/skyrimspecialedition/mods/74689) not detected.");
		}

		Hook::InstallHooks();
	}
	break;
	case SKSE::MessagingInterface::kPreLoadGame:
	case SKSE::MessagingInterface::kPostLoadGame:
	case SKSE::MessagingInterface::kNewGame:
		Manager::GetSingleton()->resetReferences();
		break;
	case SKSE::MessagingInterface::kDataLoaded:
	{
		Manager::GetSingleton()->runConstTranslation();
		Manager::GetSingleton()->installReferenceEvents();

		REX::INFO("Data Loaded!");
	}
	break;
	default:
		break;

	}
}

SKSE_PLUGIN_VERSION = []()
	{
		SKSE::PluginVersionData v;
		v.PluginName(Plugin::NAME);
		v.PluginVersion(Plugin::VERSION);
		v.AuthorName("SkyHorizon"sv);
		v.UsesAddressLibrary();
		v.UsesNoStructs();
		return v;
	}
();

SKSE_PLUGIN_QUERY(const SKSE::QueryInterface*, SKSE::PluginInfo* pluginInfo)
{
	pluginInfo->name = SKSEPlugin_Version.pluginName;
	pluginInfo->infoVersion = SKSE::PluginInfo::kVersion;
	pluginInfo->version = SKSEPlugin_Version.pluginVersion;
	return true;
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* skse)
{
	const auto manager = Manager::GetSingleton();
	manager->LoadINI();

	SKSE::Init(skse, SKSE::InitInfo{
					   .log = true,
					   .logLevel = manager->isDebugLogEnabled() ? REX::ELogLevel::Debug : REX::ELogLevel::Info,
					   .logName = Plugin::NAME.data(),
					   .trampoline = true,
					   .trampolineSize = 192,
		});

	REX::INFO("Game version: {}", skse->RuntimeVersion());

	SKSE::GetMessagingInterface()->RegisterListener(MessageListener);

	return true;
}