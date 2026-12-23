#include "Hooks.h"
#include <chrono>
#include "Manager.h"

namespace Hook
{
	struct GetLogEntryHook //QUST CNAM
	{
		static const char* thunk(RE::TESQuestStageItem* item, const RE::TESQuest* ownerQuest)
		{
			auto result = func(item, ownerQuest);

			if (!ownerQuest || !item || !item->owningStage || !result)
				return result;

			// the quest can already be in a later stage that doesn't have a log entry, so always use the stage of the item
			const std::uint32_t uniqueID = item->index + item->owningStage->data.index;
			const auto translation = Manager::GetSingleton()->getTranslation(ownerQuest->formID, uniqueID, TranslationType::kRuntimeLegacy, nullptr, result);
			return translation == nullptr ? result : translation;
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			REL::Relocation<std::uintptr_t> target{ RELOCATION_ID(24778, 25259) };
			stl::hook_function_prologue<GetLogEntryHook, 6>(target.address());
		}
	};

	struct GetDescription
	{
		static void thunk(RE::TESDescription* description, RE::BSString& out, const RE::TESForm* parent, std::uint32_t chunkID)
		{
			// In SE we hook LoadDescriptionFromFile func where the game already castet the description to TESForm
			// AE inlined, we hook the GetDescription func where the game didn't cast it yet
			const auto safeForm = parent ? parent : skyrim_cast<const RE::TESForm*>(description);

			func(description, out, safeForm, chunkID); // call original func with our cast, so we don't cast twice at least
			if (!safeForm)
				return;

			const char* translation = nullptr;

			// 0x4D414E43 == 'MANC' (CNAM)
			const bool isCNAM = chunkID == 'MANC';
			const bool isDESC = chunkID == 'CSED';
			if (isDESC || isCNAM) // skip garbage data, not caused by Skyrim but other modders
			{
				const auto type = isDESC ? TranslationType::kRuntime1 : TranslationType::kRuntime2;
				translation = Manager::GetSingleton()->getTranslation(safeForm->formID, 0, type, nullptr, {});
			}

			if (translation)
			{
				out = translation;
			}
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			REL::Relocation<std::uintptr_t> target{ REL::VariantID(14401, 14552, 0x1A0300) };
			stl::hook_function_prologue<GetDescription, 6>(target.address());
		}
	};

	struct DialogueResponseHook //INFO NAM1
	{
		// Runs for every response that is spoken, inside and outside of the dialogue menu
		static RE::DialogueResponse* thunk(RE::DialogueResponse* dialogueResponse, RE::TESTopic* topic, RE::TESTopicInfo* topicInfo, RE::TESObjectREFR* speaker, RE::TESTopicInfo::TESResponse* response)
		{
			if (topicInfo && response)
			{
				auto responseTopicInfo = topicInfo;
				while (responseTopicInfo->dataInfo)
				{
					responseTopicInfo = responseTopicInfo->dataInfo;
				}

				const auto translation = Manager::GetSingleton()->getTranslation(responseTopicInfo->formID, response->responseNumber, TranslationType::kRuntimeIndex, speaker, response->responseText);
				if (translation)
				{
					RE::setBSFixedString(response->responseText, translation);
				}
			}

			return func(dialogueResponse, topic, topicInfo, speaker, response);
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			REL::Relocation<std::uintptr_t> target{ RELOCATION_ID(34429, 35249) };
			stl::hook_function_prologue<DialogueResponseHook, 7>(target.address());
		}
	};

	struct TopicFullNameHook //DIAL FULL
	{
		// The dialogue menu only asks for the topic name if the info has no own prompt (INFO RNAM)
		static const char* thunk(const RE::TESFullName* fullName)
		{
			const auto result = func(fullName);
			if (!fullName || !result)
				return result;

			const auto topic = static_cast<const RE::TESTopic*>(fullName);
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto translation = Manager::GetSingleton()->getTranslation(topic->formID, 0, TranslationType::kRuntime1, player, result);
			return translation ? translation : result;
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			REL::Relocation<std::uintptr_t> vtbl{ RE::TESTopic::VTABLE[1] }; // TESFullName
			func = vtbl.write_vfunc(0x5, thunk);
		}
	};

	struct DialogueMenuTextHook //INFO RNAM
	{
		static void thunk(RE::MenuTopicManager::Dialogue& out, const char* source, std::uint64_t maxLen)
		{
			const char* translation = nullptr;

			const auto parentInfo = out.parentTopicInfo;
			if (parentInfo)
			{
				const auto player = RE::PlayerCharacter::GetSingleton();
				translation = Manager::GetSingleton()->getTranslation(parentInfo->formID, 0, TranslationType::kRuntime1, player, source);
			}

			func(out, translation ? translation : source, maxLen);
		};
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			// SE/VR: one call sets the text for both INFO RNAM and DIAL FULL
			// AE: both have their own call, this is the one for INFO RNAM
			REL::Relocation<std::uintptr_t> target{ RELOCATION_ID(34434, 35254), REL::Relocate(0xCC, 0x226) };
			stl::write_thunk_call<DialogueMenuTextHook>(target.address());
		}
	};

	struct InitObjectPropertiesHook //VMAD
	{
		// Runs once when a script is created, values contains the properties set in the plugin
		static bool thunk(RE::BSScript::IVMObjectBindInterface* vm, RE::BSTSmartPointer<RE::BSScript::Object>& script, ScriptValues& values, std::uint32_t numExtraDecrements)
		{
			if (script)
			{
				Manager::GetSingleton()->translateScriptProperties(*script, values);
			}
			return func(vm, script, values, numExtraDecrements);
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			REL::Relocation<std::uintptr_t> vtbl{ RE::BSScript::Internal::VirtualMachine::VTABLE[1] }; // IVMObjectBindInterface
			func = vtbl.write_vfunc(0xA, thunk);
		}
	};

	struct DataHandlerInitAllForms
	{
		// This can run multiple times, rebuild our stuff here too (since there can be new plugin files)
		// called directly after all forms are loaded (but not fully initialized yet)
		static void thunk(RE::TESDataHandler* handler)
		{
			Manager::GetSingleton()->parseTranslationFiles();
			func(handler); // first NPCCopyFromTemplateForms calls run here
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			// datahandler compile files
			REL::Relocation<std::uintptr_t> target1{ RELOCATION_ID(13645, 13753), REL::Relocate(0x341, 0x363, 0x32B) };
			stl::write_thunk_call<DataHandlerInitAllForms>(target1.address());

			// plugin hot reload
			REL::Relocation<std::uintptr_t> target2{ REL::VariantID(13672, 13785, 0x1831F0), REL::Relocate(0xB05, 0xB8B, 0xB45) };
			stl::write_thunk_call<DataHandlerInitAllForms>(target2.address());
		}
	};

	struct NPCCopyFromTemplateForms
	{
		// The game copies FULL and SHRT from the template here
		// runs for every plugin NPC after loading and for the temporary NPCs of leveled references, only those have a pickedNPC
		static void thunk(RE::TESActorBaseData* data, RE::TESNPC* pickedNPC)
		{
			if (pickedNPC) // copies from plugin NPCs, we already changed those
			{
				func(data, pickedNPC);
				return;
			}

			const auto npc = static_cast<RE::TESNPC*>(data);
			RE::storeNPCNameTemplate(npc);
			func(data, pickedNPC);
			Manager::GetSingleton()->reloadConstTranslation(npc, nullptr);
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			REL::Relocation<std::uintptr_t> vtbl{ RE::TESNPC::VTABLE[1] }; // TESActorBaseData
			func = vtbl.write_vfunc(0x4, thunk);
		}
	};

	struct ReconstructForms
	{
		// runs on save load right after finished
		// runs in the big main reset the game performs for example on main menu quit
		static void thunk(RE::BGSConstructFormsInAllFilesMap* data, bool stillLoading)
		{
			func(data, stillLoading);
			if (!data || data->count == 0)
				return;

			const auto mgr = Manager::GetSingleton();
			for (int i = 0; i < 3; i++)
			{
				const auto& list = data->constructedForms.data[i];
				for (const auto& entry : list)
				{
					const auto& form = entry.form;
					if (!form)
						continue;

					mgr->reloadConstTranslation(form, nullptr);
				}
			}
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			const bool ae2 = REL::Module::get().version() >= SKSE::RUNTIME_SSE_1_7_99;
			REL::Relocation<std::uintptr_t> target1{ REL::VariantID(34644, 35566, 0x581D10), REL::Relocate(0x3AA, ae2 ? 0x265 : 0x25F) };
			stl::write_thunk_call<ReconstructForms>(target1.address());
		}
	};

	struct MainUpdate
	{
		static void thunk()
		{
			func();

			const auto mgr = Manager::GetSingleton();
			const auto interval = mgr->getTimeInterval();
			if (interval <= 0.0f) // updates disabled
				return;

			const auto ui = RE::UI::GetSingleton();
			if (ui && ui->GameIsPaused())
				return;

			const auto bsTimer = RE::BSTimer::GetSingleton();
			const auto delta = bsTimer ? bsTimer->delta : -1.0f;
			if (delta <= 0.0f)
				return;

			static float counter = 0.0f;
			counter += delta;

			static std::vector<RE::ObjectRefHandle> refs;
			static std::size_t next{};
			if (refs.empty() && counter < interval)
				return;

			using Clock = std::chrono::steady_clock;
			const auto deadline = Clock::now() + std::chrono::microseconds{ 750 };
			if (refs.empty())
			{
				const auto tes = RE::TES::GetSingleton();
				if (!tes)
					return;

				counter = 0.0f;
				next = 0;
				// Enumeration is synchronous. Keep only weak handles across frames.
				tes->ForEachReference([](RE::TESObjectREFR* ref) {
					if (Manager::supportsConditions(ref))
						refs.emplace_back(ref->GetHandle());
					return RE::BSContainer::ForEachResult::kContinue;
				});
			}

			unsigned remaining = 32;
			while (next < refs.size() && remaining && Clock::now() < deadline)
			{
				--remaining;
				const auto ref = refs[next++].get();
				if (!Manager::supportsConditions(ref.get()))
					continue;
				const auto cell = ref->GetParentCell();
				if (!cell || cell->IsAttached())
					mgr->updateConditions(ref.get());
			}
			if (next == refs.size())
				refs.clear();
		}
		static inline REL::Relocation<decltype(thunk)> func;

		static void Install()
		{
			const auto runtime = REL::Module::get().version();

			// just kill me at this point
			int AEOffset = 0xC26;
			if (runtime >= SKSE::RUNTIME_SSE_1_7_99)
			{
				AEOffset = 0xC3D;
			}
			else if (runtime >= SKSE::RUNTIME_SSE_1_6_1130)
			{
				AEOffset = 0xC2B;
			}

			REL::Relocation<std::uintptr_t> target1{ RELOCATION_ID(35565, 36564), REL::Relocate(0x748, AEOffset, 0x7EE) };
			stl::write_thunk_call<MainUpdate>(target1.address());
		}
	};

	void InstallHooks()
	{
		DataHandlerInitAllForms::Install();
		NPCCopyFromTemplateForms::Install();
		GetDescription::Install();
		GetLogEntryHook::Install();
		DialogueResponseHook::Install();
		TopicFullNameHook::Install();
		DialogueMenuTextHook::Install();
		InitObjectPropertiesHook::Install();
		ReconstructForms::Install();
		MainUpdate::Install();

		REX::INFO("{} done!", __FUNCTION__);
	}
}