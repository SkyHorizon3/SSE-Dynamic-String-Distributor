#pragma once

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace TranslationFiles
{
	inline std::string normalizeLanguage(std::string_view language)
	{
		const auto first = language.find_first_not_of(" \t");
		if (first == std::string_view::npos)
			return {};

		std::string result{ language.substr(first, language.find_last_not_of(" \t") - first + 1) };
		// Only accept a single language identifier, never a path from the INI.
		for (auto& c : result)
		{
			if (c >= 'A' && c <= 'Z')
				c = static_cast<char>(c - 'A' + 'a');
			else if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '-' && c != '_')
				return {};
		}
		return result;
	}

	inline std::vector<std::string> collect(const std::filesystem::path& folder, std::string_view language)
	{
		namespace fs = std::filesystem;
		std::vector<std::string> files;
		const auto append = [&](const fs::path& directory) {
			std::error_code ec;
			for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec))
			{
				std::error_code statusError;
				if (!it->is_regular_file(statusError))
					continue;

				auto ext = it->path().extension().string();
				std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
				if (ext == ".json")
					files.emplace_back(it->path().string());
			}
		};

		// First match wins. Keep the language file first for identical filenames.
		if (!language.empty())
			append(folder / "Languages" / language);
		append(folder);

		const auto filename = [](const std::string& path) {
			return path.c_str() + (path.find_last_of("/\\") + 1);
		};
		std::ranges::stable_sort(files, [&](const auto& a, const auto& b) {
			return _stricmp(filename(a), filename(b)) > 0;
		});
		return files;
	}
}
