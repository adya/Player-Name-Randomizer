#pragma once
namespace PNR
{
	namespace UI
	{
		struct NameField
		{
			const char* text;
			const char* maxChars;
		};

		inline constexpr NameField vanilla{
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance.TextInputInstance.text",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.NameEntryInstance.TextInputInstance.maxChars"
		};

		inline constexpr NameField raceMenu{
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry.TextInputInstance.text",
			"_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry.TextInputInstance.maxChars"
		};

		/// Writes the name into whichever name field the loaded RaceSex menu has.
		///
		/// Presence of RaceMenu plugin doesn't tell which one it is, as the menu's interface file can be replaced separately.
		inline bool SetName(RE::GFxMovieView& menu, const char* name) {
			for (const auto& field : { raceMenu, vanilla }) {
				if (menu.IsAvailable(field.text)) {
					// Increase the limit of chars to allow longer names.
					menu.SetVariable(field.maxChars, 50);
					return menu.SetVariable(field.text, name, RE::GFxMovie::SetVarType::kNormal);
				}
			}
			return false;
		}
	}
}
