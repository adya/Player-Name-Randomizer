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
			/// Length of the displayed text, in characters.
			const char* length;
		};

		inline constexpr NameEntry vanilla{
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance.TextInputInstance",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance.TextInputInstance.text",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance.TextInputInstance.maxChars",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance.TextInputInstance.textField.length"
		};
		inline constexpr NameEntry raceMenu{
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry.TextInputInstance",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry.TextInputInstance.text",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry.TextInputInstance.maxChars",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry.TextInputInstance.textField.length"
		};

		/// Name entries of all known menus. Only one of them is present in the loaded menu.
		inline constexpr std::array nameEntries{ raceMenu, vanilla };

		/// Longest name the name field accepts. The VR keyboard holds fewer characters than the field on flat screens.
		inline std::size_t MaxNameLength() {
			return REL::Module::IsVR() ? 25 : 50;
		}

		/// Puts the cursor of the focused text field after its last character.
		inline void MoveCursorToEnd(RE::GFxMovieView& menu, const NameEntry& field) {
			RE::GFxValue length;
			RE::GFxValue selection;
			if (!menu.GetVariable(&length, field.length) || !length.IsNumber() || !menu.GetVariable(&selection, "_global.Selection")) {
				logger::error("Failed to move the cursor of the name field.");
				return;
			}

			// An empty selection at the end is just the cursor.
			const std::array<RE::GFxValue, 2> range{ length, length };
			if (!selection.Invoke("setSelection", nullptr, range.data(), range.size())) {
				logger::error("Failed to move the cursor of the name field.");
			}
		}

		/// Writes the name into whichever name field the loaded RaceSex menu has.
		///
		/// Presence of RaceMenu plugin doesn't tell which one it is, as the menu's interface file can be replaced separately.
		inline bool SetName(RE::GFxMovieView& menu, const char* name) {
			for (const auto& field : nameEntries) {
				if (menu.IsAvailable(field.text)) {
					// Change the limit of chars to allow longer names.
					menu.SetVariable(field.maxChars, static_cast<double>(MaxNameLength()));
					if (!menu.SetVariable(field.text, name, RE::GFxMovie::SetVarType::kNormal)) {
						return false;
					}
					MoveCursorToEnd(menu, field);
					return true;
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
