#include "TranslationSets.h"
#include <cassert>
#include <filesystem>
#include <iostream>
#include <tuple>

struct Legacy
{
	std::string form_id, type, string;
	std::optional<std::string> original;
	std::optional<std::uint32_t> index;
	std::optional<std::string> editor_id;
	std::optional<std::vector<std::string>> conditions;
};

auto fields(const auto& row)
{
	return std::tie(row.form_id, row.type, row.string, row.original, row.index, row.editor_id, row.conditions);
}

int main(int argc, char** argv)
{
	using namespace TranslationSets;
	assert(localID("FE0176CD") == 0xFE0176CD);
	assert(localID("050176CD") == 0x050176CD);
	assert(!fits(localID("0x176CD"), true));
	assert(!fits(localID("FE0176CD"), true));
	assert(fits(0xFFF, true) && !fits(0x1000, true));
	assert(fits(0xFFFFFF, false) && !fits(0x1000000, false));
	assert(!localID("0x") && !localID("FFFg") && !localID("100000000"));
	std::string input = R"([
		{"form_id":"0xABC|A.esp","type":"BOOK FULL","string":"legacy"},
		{"plugin":"A.esp","plugin_type":"full","translations":[
			{"form_id":"0x801","type":"BOOK FULL","string":"full"}]},
		{"plugin":"A.esp","plugin_type":"light","translations":[
			{"form_id":"0x801","type":"BOOK FULL","string":"light","index":1,"conditions":["x"]},
			{"form_id":"0x12801","type":"BOOK FULL","string":"collision"},
			{"form_id":"801|B.esp","type":"BOOK FULL","string":"escape"},
			{"form_id":"FFF","type":"VMAD","string":"last","vmad":{"script":"Example","property":"Name"}}]},
		{"plugin":"A.esp","translations":[{"form_id":"801","type":"BOOK FULL","string":"untyped"}]},
		{"plugin":"A.esp","plugin_type":42,"translations":[]},
		{"plugin":"A.esp","plugin_type":"light","translations":{}},
		{"plugin":"A.esp","plugin_type":"any","translations":[]},
		{"plugin":"A.esp","plugin_type":"unknown","translations":[]},
		{"plugin":"B.esp","plugin_type":"light","translations":[{"form_id":"801","type":"BOOK FULL","string":"missing"}]}
	])";
	for (bool light : { false, true }) {
		std::vector<ParseData> rows;
		assert(!glz::read<options>(rows, input));
		int errors = 0;
		std::string result;
		dispatch(rows, [light](const std::string& name) -> std::optional<bool> {
			if (name == "A.esp") return light;
			return std::nullopt;
		}, [&](const ParseData& item) {
			result += item.string;
			if (item.type == "VMAD")
				assert(item.vmad.str == R"({"script":"Example","property":"Name"})");
			if (item.string == "light")
				assert(item.form_id == "0x801|A.esp" && item.index == 1 && item.conditions->at(0) == "x");
		}, [&](std::string_view) { ++errors; });
		assert(result == (light ? "lastlightlegacy" : "fulllegacy"));
		assert(errors == (light ? 7 : 4));
	}
	std::cout << "Selection and ID tests passed\n";
	if (argc != 2) return 0;
	size_t files = 0, total = 0, invalid = 0;
	for (auto& f : std::filesystem::recursive_directory_iterator(argv[1])) {
		if (f.path().extension() != ".json") continue;
		std::string buf;
		std::vector<Legacy> old;
		std::vector<ParseData> rows;
		const auto file = f.path().string();
		const auto before = glz::read_file_json<options>(old, file, buf);
		const auto after = glz::read_file_json<options>(rows, file, buf);
		assert(bool(before) == bool(after));
		if (after) { std::cout << "Rejected by both: " << file << '\n'; ++invalid; continue; }
		auto i = old.size();
		dispatch(rows, [](const auto&) { return std::optional<bool>{}; },
			[&](const auto& row) {
				assert(i && fields(row) == fields(old.at(--i)));
				++total;
			}, [](std::string_view) { assert(false); });
		assert(i == 0);
		++files;
	}
	std::cout << files << " matching files, " << total << " entries, " << invalid << " rejected by both\n";
}
