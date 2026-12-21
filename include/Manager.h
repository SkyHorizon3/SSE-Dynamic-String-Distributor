#pragma once
#include "Shared.h"
#include <unordered_set>

class Manager :
	public REX::Singleton<Manager>
{
public:
	void LoadINI();
	bool isDebugLogEnabled() const noexcept { return m_debugLog; }
	float getTimeInterval() const noexcept { return m_updateInterval; }

	void parseTranslationFiles();
	void runConstTranslation();
	void reloadConstTranslation(RE::TESForm* form, RE::TESObjectREFR* ref);

	const char* getTranslation(const RE::FormID formID, const std::uint32_t index, const TranslationType type, RE::TESObjectREFR* ref, std::string_view originalText);
	void translateScriptProperties(const RE::BSScript::Object& script, ScriptValues& values) const;
	static bool supportsConditions(const RE::TESObjectREFR* ref);
	void updateConditions(RE::TESObjectREFR* ref);
	void installReferenceEvents();
	void resetReferences();
	void refreshReferences(bool due, float delta);

private:
	inline static constexpr const char* DSD_PATH = "Data/SKSE/Plugins/DynamicStringDistributor";

	void enumerateLoadOrder();
	std::vector<std::string> processFolders();
	std::vector<std::string> processFiles(const std::string_view folder);
	std::tuple<RE::FormID, RE::TESFile*> extractFormIDAndPlugin(const std::string& formIDEntry, const std::string& file);
	void processEntry(ParseData& entry, const std::string& file);
	bool constTranslationContains(const RE::FormID formID, const TranslationType type, const std::optional<std::uint32_t> index) const;
	void setConstString(RE::TESForm* form, ConstData& entry, RE::TESObjectREFR* ref);
	bool isPlayer(const RE::FormID formID) const;

	StringMap<std::pair<RE::TESFile*, std::uint32_t>> m_loadOrder;
	MultiMap<RE::FormID, ConstData> m_constTranslation;
	FlatMap<RE::FormID, TranslationData> m_runtimeMap1;
	FlatMap<std::uint64_t, TranslationData> m_runtimeMap2;
	StringMap<TranslationData> m_legacyMap;
	FlatMap<RE::FormID, std::vector<ScriptData>> m_scriptMap; // sorted by priority

	std::unordered_set<RE::FormID> m_conditionalSources;
	bool m_hasConditionalNPCs{};

	// INI
	bool m_debugLog{ false };
	bool m_debugInfo{ false };
	bool m_enablePlayerRef{ false };
	float m_updateInterval{ 5.0f };  // normally around 5 seconds, changes with time scale
};