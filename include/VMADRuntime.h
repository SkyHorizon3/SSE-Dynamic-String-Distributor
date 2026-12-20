#pragma once
#include "VMADStrings.h"
#include <atomic>
#include <memory>

namespace VMADRuntime
{
	using namespace RE::BSScript;
	using Ptr = RE::BSTSmartPointer<Object>;
	using Map = RE::BSTScrapHashMap<RE::BSFixedString, Variable>;
	using Interface = IVMObjectBindInterface;
	using Table = VMADStrings::Table;
	inline Table pending;
	inline std::atomic<std::shared_ptr<const Table>> active;

	inline bool queue(RE::FormID id, const ParseData& row)
	{
		auto* form = RE::TESForm::LookupByID(id);
		auto* vm = Internal::VirtualMachine::GetSingleton();
		auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
		if (!form || !policy)
			return false;
		const auto key = policy->GetHandleForObject(form->GetFormType(), form);
		return key != policy->EmptyHandle() && VMADStrings::add(pending, key, row);
	}

	// During construction the handle and initial values arrive through separate
	// calls. Use the incoming map if already bound, otherwise the populated object.
	inline void translate(Ptr& obj, RE::VMHandle handle, Map* values)
	{
		const auto table = active.load();
		if (!table || !obj)
			return;
		const auto count = VMADStrings::translateObject<Variable>(*table, handle, *obj, values);
		if (count)
			REX::DEBUG("VMAD {} {} {:X} matched {}", values ? "init" : "bind", obj->GetTypeInfo()->GetName(), handle, count);
	}

	struct Bind
	{
		static void thunk(Interface* self, Ptr& obj, RE::VMHandle handle, bool disk)
		{
			if (disk)
				translate(obj, handle, nullptr);
			original(self, obj, handle, disk);
		}
		static inline REL::Relocation<decltype(thunk)> original;
	};
	struct Init
	{
		static bool thunk(Interface* self, Ptr& obj, Map& values, std::uint32_t extra)
		{
			if (obj && !values.empty())
				translate(obj, obj->GetHandle(), &values);
			return original(self, obj, values, extra);
		}
		static inline REL::Relocation<decltype(thunk)> original;
	};
	inline void publish()
	{
		if (pending.empty()) {
			active.store(nullptr);
			REX::INFO("VMAD targets 0");
			return;
		}
		static const bool hooked = [] {
			REL::Relocation<std::uintptr_t> vt{ Internal::VirtualMachine::VTABLE[1] };
			Bind::original = vt.write_vfunc(0x03, Bind::thunk);
			Init::original = vt.write_vfunc(0x0A, Init::thunk);
			return true;
		}();
		REX::INFO("VMAD hooks {} targets {}", hooked, pending.size());
		active.store(std::make_shared<const Table>(std::move(pending)));
	}
}
