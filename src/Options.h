#pragma once

namespace PNR
{
	namespace Options
	{
		namespace General
		{
			struct Mapping
			{
				std::string  nameDefinition;
				std::uint8_t maleChance{ 100 };
				std::uint8_t femaleChance{ 100 };
			};

			struct RaceMapping
			{
				/// INI key that provides `definitions`.
				std::string key;
				/// Other INI keys that refer to the same race, but are not used.
				std::vector<std::string> shadowedKeys;
				std::vector<Mapping>     definitions;

				/// Names are picked only when there is at least one definition and all of them are loaded.
				[[nodiscard]] bool IsActive() const;
			};

			inline std::unordered_map<RE::FormID, RaceMapping> mapping{};
		}

		namespace Hotkeys
		{
			inline std::string generate = "Insert";
			inline std::string reloadSettings = "RCtrl+L";
		}

		void Load();

		/// Writes current hotkeys to the INI file.
		void SaveHotkeys();

		/// Writes the mapping of a single race to the INI file. A race without definitions is removed from the file.
		/// Other entries are left untouched.
		void SaveMapping(RE::FormID race);
	}
}
