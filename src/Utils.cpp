#include "Utils.h"

namespace Utils
{
	// Get the file that defines the record through the formID index
	// The problem is that the internal file array is wrong in an edge case with REFR forms:
	// It returns wrong file for REFR records defined in esm files when another esm file adds the persistent flag in an override
	// It's not a bug, just bullshit caused by the plugin system since it obviously can't know if 
	// a record is persistent if the flag is added later in another plugin
	const RE::TESFile* getFormBasePlugin(const RE::TESForm* const form)
	{
		const auto handler = RE::TESDataHandler::GetSingleton();

		if (!form || !handler)
			return nullptr;

		const auto formID = form->formID;
		const auto expected = (formID & 0xFF000000) == 0xFE000000 ?
			handler->LookupLoadedLightModByIndex(static_cast<std::uint16_t>((0x00FFF000 & formID) >> 12)) :
			handler->LookupLoadedModByIndex(static_cast<std::uint8_t>((0xFF000000 & formID) >> 24));

		return expected;
	}

	std::string getModName(const RE::TESForm* const form)
	{
		if (!form)
			return {};

		const auto file = getFormBasePlugin(form);
		if (!file)
			return {};

		std::string_view filename = file ? file->GetFilename() : "";
		return REX::STR::TO_LOWER(filename);
	}

	RE::FormID getTrimmedFormID(const RE::TESForm* const form)
	{
		if (!form)
			return 0;

		const auto file = getFormBasePlugin(form);
		if (!file)
			return 0;

		RE::FormID formID = form->GetFormID() & 0xFFFFFF; // remove file index -> 0x00XXXXXX
		if (file->IsLight())
		{
			formID &= 0xFFF; // remove ESL index -> 0x00000XXX
		}

		return formID;
	}

	RE::FormID getRuntimeFormID(const RE::TESFile* file, const RE::FormID raw)
	{
		if (!file)
			return raw;

		if (file->IsLight())
			return (raw & 0xFFF) | 0xFE000000 | file->smallFileCompileIndex << 12;

		return (raw & 0xFFFFFF) | file->compileIndex << 24;
	}

	RE::FormID convertToFormID(std::string_view input)
	{
		constexpr auto whitespace = " \t\r\n"sv;
		const auto first = input.find_first_not_of(whitespace);
		if (first == std::string_view::npos)
			return 0;
		input = input.substr(first, input.find_last_not_of(whitespace) - first + 1);

		if (input.starts_with("0x"sv) || input.starts_with("0X"sv))
		{
			input.remove_prefix(2);
		}
		else if (input.length() == 8) // remove file index
		{
			const bool isLight = REX::STR::IEQUALS(input.substr(0, 2), "FE"sv);
			input.remove_prefix(isLight ? 5 : 2);
		}

		RE::FormID formID = 0;
		const auto end = input.data() + input.size();
		const auto [ptr, ec] = std::from_chars(input.data(), end, formID, 16);
		return ec == std::errc{} && ptr == end ? formID : 0;
	}

	RE::TESForm* getBaseObject(RE::TESObjectREFR* ref)
	{
		if (!ref)
			return nullptr;

		switch (ref->GetFormType())
		{
		case RE::FormType::Reference: // REFR
		{
			return ref->GetBaseObject();
		}
		case RE::FormType::ActorCharacter: // ACHR
		{
			return RE::getNPCNameBase(ref);
		}
		/*	case RE::FormType::Hazard: // HAZD
			{

			}
			break;*/
		default:
			return nullptr;
		}

	}
}