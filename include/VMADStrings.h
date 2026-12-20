#pragma once
#include "Shared.h"
#include <unordered_map>

namespace VMADStrings
{
	struct Address { std::string script, property; };
	struct Rule { Address target; std::string original, replacement; };
	using Table = std::unordered_map<std::uint64_t, std::vector<Rule>>;

	inline bool add(Table& table, std::uint64_t handle, const ParseData& row)
	{
		Address a;
		if (row.type != "VMAD" || row.index || row.conditions || row.editor_id ||
			!row.original || row.original->empty() || row.string.empty() ||
			row.vmad.str.empty() || glz::read<glz::opts{ .error_on_unknown_keys = false }>(a, row.vmad.str))
			return false;
		for (const auto* s : { &a.script, &a.property })
			if (s->empty() || s->find('\0') != std::string::npos)
				return false;
		if (row.string.find('\0') != std::string::npos || row.original->find('\0') != std::string::npos)
			return false;
		auto& rules = table[handle];
		for (const auto& rule : rules)
			if (rule.target.script == a.script && rule.target.property == a.property)
				return false;
		rules.push_back({ std::move(a), *row.original, row.string });
		return true;
	}

	template<class Resolve>
	unsigned applyRules(const std::vector<Rule>& rules, std::string_view script, Resolve resolve)
	{
		unsigned count = 0;
		for (const auto& rule : rules) {
			if (rule.target.script != script)
				continue;
			auto* value = resolve(rule.target.property);
			if (value && value->IsString() && value->GetString() == rule.original) {
				value->SetString(rule.replacement);
				++count;
			}
		}
		return count;
	}

	template<class Variable, class Object, class Map>
	unsigned translateObject(const Table& table, std::uint64_t handle, Object& obj, Map* values)
	{
		const auto it = table.find(handle);
		if (it == table.end())
			return 0;
		auto* type = obj.GetTypeInfo();
		if (!type || !type->GetName())
			return 0u;
		return applyRules(it->second, type->GetName(),
			[&](const std::string& name) -> Variable* {
				auto* props = type->GetPropertyIter();
				for (std::uint32_t k = 0; props && k < type->GetNumProperties(); ++k) {
					const auto& prop = props[k];
					if (name != prop.name.c_str())
						continue;
					if (!prop.info.type.IsString() || prop.info.autoVarIndex < 0)
						return nullptr;
					if (!values)
						return obj.GetProperty(prop.name);
					auto value = values->find(prop.name);
					return value == values->end() ? nullptr : &value->second;
				}
				return nullptr;
			});
	}
}
