#pragma once
#include "LookupNameDefinitions.h"
#include "Randomizer.h"

namespace PNR
{
	namespace UI
	{
		/// Movie clip that holds the name entry among other panels of the RaceSex menu.
		inline constexpr auto panels = "_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance";

		/// Paths to the parts of a name entry.
		struct NameEntry
		{
			const char* path;
			const char* input;
			const char* text;
			const char* maxChars;
		};

		inline constexpr NameEntry vanilla{
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance.TextInputInstance",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance.TextInputInstance.text",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance.TextInputInstance.maxChars"
		};
		inline constexpr NameEntry raceMenu{
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry.TextInputInstance",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry.TextInputInstance.text",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry.TextInputInstance.maxChars"
		};

		/// Name entries of all known menus. Only one of them is present in the loaded menu.
		inline constexpr std::array nameEntries{ raceMenu, vanilla };

		/// Longest name the name field accepts. The VR keyboard holds fewer characters than the field on flat screens.
		inline std::size_t MaxNameLength() {
			return REL::Module::IsVR() ? 25 : 50;
		}

		/// Writes the name into whichever name field the loaded RaceSex menu has.
		///
		/// Presence of RaceMenu plugin doesn't tell which one it is, as the menu's interface file can be replaced separately.
		inline bool SetName(RE::GFxMovieView& menu, const char* name) {
			for (const auto& field : nameEntries) {
				if (menu.IsAvailable(field.text)) {
					// Change the limit of chars to allow longer names.
					menu.SetVariable(field.maxChars, static_cast<double>(MaxNameLength()));
					return menu.SetVariable(field.text, name, RE::GFxMovie::SetVarType::kNormal);
				}
			}
			return false;
		}

		/// Picks a random name for the player and writes it into the name field of the RaceSex menu.
		inline void GenerateName() {
			const auto name = Randomizer::Manager::GetSingleton()->MakeName();
			if (name == empty) {
				logger::error("Failed to pick a name.");
				return;
			}

			const auto ui = RE::UI::GetSingleton();
			const auto menu = ui ? ui->GetMovieView(RE::RaceSexMenu::MENU_NAME) : nullptr;
			if (!menu || !SetName(*menu, name.c_str())) {
				logger::error("Failed to set a name.");
			}
		}
	}
}
