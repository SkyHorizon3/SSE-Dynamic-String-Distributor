// Standalone test: cl /std:c++latest /EHsc /Iinclude tests\TranslationFiles.cpp
#include "TranslationFiles.h"

#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>

int main(int argc, char** argv)
{
	namespace fs = std::filesystem;
	using namespace TranslationFiles;
	assert(normalizeLanguage(" RUSSIAN\t") == "russian");
	assert(normalizeLanguage("zh-Hans") == "zh-hans");
	assert(normalizeLanguage("pt_BR") == "pt_br");
	for (auto invalid : { "", " ", ".", "..", "../english", "C:\\temp", "en/ru" })
		assert(normalizeLanguage(invalid).empty());

	const auto folder = fs::temp_directory_path() / ("dsd-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	if (!fs::create_directory(folder))
		return 1;
	const auto ru = folder / "Languages" / "russian";
	const auto de = folder / "Languages" / "german";
	fs::create_directories(ru / "nested");
	fs::create_directories(de);
	for (const auto& path : { folder / "Z.json", folder / "A.json", ru / "a.json", ru / "B.JSON",
		ru / "ignored.txt", ru / "nested" / "C.json", de / "X.json" })
		std::ofstream(path) << "[]";

	using Files = std::vector<std::string>;
	const Files common{ (folder / "Z.json").string(), (folder / "A.json").string() };
	assert(collect(folder, "") == common);
	assert(collect(folder, "english") == common);
	assert((collect(folder, "russian") == Files{ common.front(), (ru / "B.JSON").string(), (ru / "a.json").string(), common.back() }));
	assert((collect(folder, "german") == Files{ common.front(), (de / "X.json").string(), common.back() }));
	const auto overwrite = folder / "overwrite";
	const auto only = overwrite / "Languages" / "russian" / "Only.json";
	fs::create_directories(only.parent_path());
	std::ofstream(only) << "[]";
	assert(collect(overwrite, "english").empty());
	assert(collect(overwrite, normalizeLanguage("RUSSIAN")) == Files{ only.string() });
	fs::remove_all(folder);
	assert(collect(folder, "russian").empty());
	std::cout << "Language selection tests passed\n";

	// Optional regression check against a directory of legacy translations.
	if (argc == 2)
	{
		std::size_t count = 0;
		for (const auto& dir : fs::directory_iterator(argv[1]))
		{
			if (!dir.is_directory())
				continue;
			Files legacy;
			for (const auto& file : fs::directory_iterator(dir))
			{
				auto ext = file.path().extension().string();
				std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
				if (file.is_regular_file() && ext == ".json")
					legacy.push_back(file.path().string());
			}
			std::ranges::sort(legacy, [](const auto& a, const auto& b) { return _stricmp(a.c_str(), b.c_str()) > 0; });
			assert(collect(dir, "") == legacy);
			count += legacy.size();
		}
		std::cout << "Legacy files in original order: " << count << '\n';
	}
}
