#pragma once
#include <charconv>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>
#include <glaze/json.hpp>

struct ParseData
{
	std::string form_id;
	std::string type;
	std::string string;
	std::optional<std::string> original;
	std::optional<std::uint32_t> index;
	std::optional<std::string> editor_id;
	std::optional<std::vector<std::string>> conditions;
	std::optional<std::string> plugin;
	glz::raw_json_view plugin_type{};
	glz::raw_json_view translations{};
};

namespace TranslationSets
{
	inline constexpr glz::opts options{ .error_on_unknown_keys = false };

	inline std::uint32_t localID(std::string_view text, bool legacy)
	{
		const bool prefixed = text.starts_with("0x") || text.starts_with("0X");
		if (prefixed)
			text.remove_prefix(2);
		std::uint32_t id{};
		const auto end = text.data() + text.size();
		const auto result = std::from_chars(text.data(), end, id, 16);
		if (result.ec != std::errc{} || result.ptr != end)
			return 0;
		// The old eight-digit notation includes a load index.
		if (legacy && !prefixed && text.size() == 8)
			return id & ((id >> 24) == 0xFE ? 0xFFFu : 0xFFFFFFu);
		return id;
	}

	inline bool fits(std::uint32_t id, bool light)
	{
		return id && id <= (light ? 0xFFFu : 0xFFFFFFu);
	}

	template <class Lookup, class Emit, class Report>
	void dispatch(std::vector<ParseData>& rows, Lookup lookup, Emit emit, Report report)
	{
		for (auto& row : std::views::reverse(rows))
		{
			std::optional<std::string> kind;
			if (!row.plugin_type.str.empty() && glz::read<options>(kind.emplace(), row.plugin_type.str))
			{
				report("Expected a string for plugin_type");
				continue;
			}
			if (row.translations.str.empty() && !row.plugin)
			{
				if (kind && *kind != "any")
				{
					const auto pos = row.form_id.find('|');
					if (pos == std::string::npos || (*kind != "full" && *kind != "light"))
					{
						report("Invalid legacy plugin_type or form_id");
						continue;
					}
					const auto light = lookup(row.form_id.substr(pos + 1));
					if (!light || *light != (*kind == "light"))
						continue;
				}
				emit(row);
				continue;
			}
			if (!row.plugin || row.plugin->empty() || row.plugin->contains('|') ||
				!kind || (*kind != "full" && *kind != "light") || row.translations.str.empty())
			{
				report("Expected plugin, plugin_type (full or light) and translations");
				continue;
			}
			const auto light = lookup(*row.plugin);
			if (!light || *light != (*kind == "light"))
				continue;

			std::vector<ParseData> entries;
			if (glz::read<options>(entries, row.translations.str))
			{
				report("Invalid translations array for " + *row.plugin);
				continue;
			}
			for (auto& entry : std::views::reverse(entries))
			{
				if (!fits(localID(entry.form_id, false), *light) || entry.type.empty() ||
					entry.plugin || !entry.plugin_type.str.empty() || !entry.translations.str.empty())
				{
					report("Invalid grouped entry: " + entry.form_id + "|" + *row.plugin);
					continue;
				}
				entry.form_id += "|" + *row.plugin;
				emit(entry);
			}
		}
	}
}
