#include "Menu.h"

#include "CLIBUtil/hotkeys.hpp"
#include "Hotkeys.h"
#include "LookupNameDefinitions.h"
#include "Options.h"
#include "UI.h"

#include <SKSEMCP/SKSEMenuFramework.hpp>

using namespace ImGuiMCP;

namespace PNR
{
	namespace Menu
	{
		namespace
		{
			using clib_util::hotkeys::KeyCombination;

			constexpr ImVec4 warningColor{ 1.0f, 0.5f, 0.0f, 1.0f };

			constexpr std::uint32_t escapeKey = 1;
			constexpr std::uint32_t leftMouseKey = 256;

			void ShowTooltip(const char* text) {
				if (IsItemHovered()) {
					BeginTooltip();
					PushTextWrapPos(GetFontSize() * 35.0f);
					TextUnformatted(text);
					PopTextWrapPos();
					EndTooltip();
				}
			}

			// ---- Hotkeys ----

			struct HotkeyBinding
			{
				const char*     label;
				const char*     tooltip;
				const char*     defaultPattern;
				std::string*    pattern;
				KeyCombination* hotkey;

				void Apply(std::string_view newPattern) const {
					if (hotkey->SetPattern(newPattern)) {
						*pattern = newPattern;
						Options::SaveHotkeys();
						logger::info("{} hotkey changed to '{}'", label, *pattern);
					} else {
						// SetPattern disables the combination on failure, so restore the previous one.
						hotkey->SetPattern(*pattern);
						logger::error("Failed to set '{}' as a hotkey for {}", newPattern, label);
					}
				}
			};

			/// Builds a hotkey pattern with modifiers listed first.
			std::string MakePattern(const std::set<std::uint32_t>& keys) {
				// Left and right Ctrl, Shift and Alt.
				static const std::set<std::uint32_t> modifiers{ 29, 157, 42, 54, 56, 184 };

				std::vector<std::uint32_t> ordered(keys.begin(), keys.end());
				std::ranges::stable_partition(ordered, [](auto key) { return modifiers.contains(key); });

				std::string pattern;
				for (const auto key : ordered) {
					const auto name = clib_util::hotkeys::details::GetNameByKey(key);
					if (!pattern.empty())
						pattern += " + ";
					pattern += name == "numplus"sv ? "num+"sv : name;
				}
				return pattern;
			}

			/// Collects keys that are held together and assigns them to a binding once any of them is released.
			struct HotkeyCapture
			{
				std::optional<HotkeyBinding> target;
				std::set<std::uint32_t>      keys;

				void Start(const HotkeyBinding& binding) {
					target = binding;
					keys.clear();
				}

				void Stop() {
					target.reset();
					keys.clear();
				}

				void Finish() {
					try {
						target->Apply(MakePattern(keys));
					} catch (const std::range_error&) {
						// Keys without a name can't be written to the INI.
						logger::warn("Pressed key combination is not supported");
					}
					Stop();
				}

				/// Returns true when the event is consumed by the capture.
				bool Process(RE::InputEvent* event) {
					if (!target || !event) {
						return false;
					}

					const auto button = event->AsButtonEvent();
					if (!button || !button->HasIDCode()) {
						return false;
					}

					auto key = button->GetIDCode();
					switch (button->GetDevice()) {
					case RE::INPUT_DEVICE::kMouse:
						key += SKSE::InputMap::kMacro_MouseButtonOffset;
						break;
					case RE::INPUT_DEVICE::kGamepad:
						key = SKSE::InputMap::GamepadMaskToKeycode(key);
						break;
					default:
						break;
					}

					// Left mouse button is left to the menu, so that Cancel button keeps working.
					if (key == leftMouseKey) {
						return false;
					}

					if (key == escapeKey) {
						Stop();
						return true;
					}

					if (button->IsPressed()) {
						keys.insert(key);
					} else if (button->IsUp() && !keys.empty()) {
						Finish();
					}
					return true;
				}
			};

			HotkeyCapture capture;

			bool __stdcall OnInput(RE::InputEvent* event) {
				return capture.Process(event);
			}

			void __stdcall OnMenuEvent(SKSEMenuFramework::Model::EventType type) {
				// Otherwise an unfinished capture would keep swallowing input.
				if (type == SKSEMenuFramework::Model::EventType::kCloseMenu) {
					capture.Stop();
				}
			}

			void RenderHotkey(const HotkeyBinding& binding) {
				PushID(binding.label);

				Text("%s", binding.label);
				ShowTooltip(binding.tooltip);

				if (capture.target && capture.target->pattern == binding.pattern) {
					TextColored(warningColor, "Press a key combination... (Esc to cancel)");
					SameLine();
					if (Button("Cancel")) {
						capture.Stop();
					}
				} else {
					if (Button(fmt::format("{}###Rebind", *binding.pattern).c_str(), ImVec2(220, 0))) {
						capture.Start(binding);
					}
					ShowTooltip("Click, then press the new key combination");
					SameLine();
					if (Button("Reset")) {
						capture.Stop();
						binding.Apply(binding.defaultPattern);
					}
					ShowTooltip(binding.defaultPattern);
				}

				Spacing();
				PopID();
			}

			void __stdcall RenderHotkeys() {
				const auto manager = Hotkeys::Manager::GetSingleton();

				TextWrapped("Hotkeys work only while the RaceSex menu (character creation) is open.");
				Spacing();

				RenderHotkey({ "Generate Name", "Picks a random name and puts it into the name field", "Insert",
					&Options::Hotkeys::generate, &manager->generate });
				RenderHotkey({ "Reload Settings", "Reloads PlayerNameRandomizer.ini", "RCtrl+L",
					&Options::Hotkeys::reloadSettings, &manager->reloadSettings });

				if (manager->generate.GetPattern() == manager->reloadSettings.GetPattern()) {
					TextColored(warningColor, "Both actions use the same hotkey, so Reload Settings will never trigger.");
				}
			}

			// ---- Race Mapping ----

			std::optional<RE::FormID> raceToRemove;
			bool                      showAllRaces = false;

			std::string RaceLabel(const RE::TESRace* race) {
				return fmt::format("{} ({}) [0x{:X}]", race->GetName(), race->GetFormEditorID(), race->formID);
			}

			std::string MakeRaceKey(const RE::TESRace* race) {
				const auto file = race->GetFile(0);
				if (!file || std::string_view(file->fileName) == "Skyrim.esm"sv) {
					return fmt::format("0x{:X}", race->formID);
				}
				return fmt::format("0x{:X}~{}", race->GetLocalFormID(), std::string_view(file->fileName));
			}

			void RenderAddRace() {
				SetNextItemWidth(400);
				if (BeginCombo("##AddRace", "Add race...")) {
					if (const auto dataHandler = RE::TESDataHandler::GetSingleton()) {
						for (const auto race : dataHandler->GetFormArray<RE::TESRace>()) {
							if (!race || Options::General::mapping.contains(race->formID) || (!showAllRaces && !race->GetPlayable()))
								continue;

							if (Selectable(RaceLabel(race).c_str())) {
								// Written to the INI once the first definition is added.
								Options::General::mapping[race->formID].key = MakeRaceKey(race);
							}
						}
					}
					EndCombo();
				}
				SameLine();
				Checkbox("Show non-playable", &showAllRaces);
			}

			void RenderAddDefinition(RE::FormID raceID, Options::General::RaceMapping& raceMapping) {
				SetNextItemWidth(400);
				if (BeginCombo("##AddDefinition", "Add name definition...")) {
					std::set<std::string_view> names;
					for (const auto& [name, definition] : loadedDefinitions) {
						// These characters are separators in the INI.
						if (name.find_first_of(",@") == std::string::npos)
							names.insert(name);
					}
					for (const auto& mapping : raceMapping.definitions) {
						names.erase(mapping.nameDefinition);
					}

					for (const auto name : names) {
						const std::string definition(name);
						if (Selectable(definition.c_str())) {
							raceMapping.definitions.push_back({ definition });
							Options::SaveMapping(raceID);
						}
					}
					EndCombo();
				}
			}

			/// Returns true once the user finished changing the value.
			bool RenderChance(const char* label, std::uint8_t& chance) {
				int value = chance;
				SetNextItemWidth(180);
				if (SliderInt(label, &value, 0, 100, "%d%%")) {
					chance = static_cast<std::uint8_t>(std::clamp(value, 0, 100));
				}
				return IsItemDeactivatedAfterEdit();
			}

			void RenderRace(RE::FormID raceID, Options::General::RaceMapping& raceMapping) {
				auto&                      definitions = raceMapping.definitions;
				std::optional<std::size_t> definitionToRemove;

				for (std::size_t i = 0; i < definitions.size(); ++i) {
					auto& mapping = definitions[i];
					PushID(mapping.nameDefinition.c_str());

					if (SmallButton("X")) {
						definitionToRemove = i;
					}
					ShowTooltip("Remove this name definition");
					SameLine();

					if (loadedDefinitions.contains(mapping.nameDefinition)) {
						Text("%s", mapping.nameDefinition.c_str());
					} else {
						TextColored(warningColor, "%s (not found)", mapping.nameDefinition.c_str());
					}

					Indent();
					auto changed = RenderChance("Male", mapping.maleChance);
					SameLine();
					changed |= RenderChance("Female", mapping.femaleChance);
					if (changed) {
						Options::SaveMapping(raceID);
					}
					Unindent();

					PopID();
				}

				if (definitionToRemove) {
					definitions.erase(definitions.begin() + *definitionToRemove);
					Options::SaveMapping(raceID);
				}

				Spacing();
				RenderAddDefinition(raceID, raceMapping);

				if (Button("Remove race")) {
					raceToRemove = raceID;
				}
			}

			void RenderRemoveConfirmation() {
				constexpr auto title = "Remove race mapping?";

				if (raceToRemove) {
					OpenPopup(title);
				}

				if (BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
					const auto race = raceToRemove ? RE::TESForm::LookupByID<RE::TESRace>(*raceToRemove) : nullptr;
					Text("%s", race ? RaceLabel(race).c_str() : "");
					Text("It will be deleted from PlayerNameRandomizer.ini.");
					Spacing();

					if (Button("Yes", ImVec2(120, 0))) {
						if (raceToRemove && Options::General::mapping.contains(*raceToRemove)) {
							Options::General::mapping.at(*raceToRemove).definitions.clear();
							Options::SaveMapping(*raceToRemove);
							Options::General::mapping.erase(*raceToRemove);
						}
						raceToRemove.reset();
						CloseCurrentPopup();
					}
					SameLine();
					if (Button("No", ImVec2(120, 0))) {
						raceToRemove.reset();
						CloseCurrentPopup();
					}
					EndPopup();
				}
			}

			void __stdcall RenderMapping() {
				if (loadedDefinitions.empty()) {
					TextColored(warningColor, "No Name Definitions are loaded.");
				}

				TextWrapped("Name definitions used for each race, with chances to use them for male and female characters. Changes are saved immediately.");
				Spacing();
				RenderAddRace();
				Separator();

				std::vector<std::pair<std::string, RE::FormID>> races;
				for (const auto& [raceID, raceMapping] : Options::General::mapping) {
					if (const auto race = RE::TESForm::LookupByID<RE::TESRace>(raceID))
						races.emplace_back(RaceLabel(race), raceID);
				}
				std::ranges::sort(races);

				for (const auto& [label, raceID] : races) {
					auto&      raceMapping = Options::General::mapping.at(raceID);
					const auto header = fmt::format("{}{}###{:X}", label, raceMapping.IsActive() ? "" : " - inactive", raceID);

					PushID(header.c_str());
					if (CollapsingHeader(header.c_str())) {
						Indent();
						if (!raceMapping.IsActive()) {
							TextColored(warningColor, "Inactive: add a name definition, or remove the ones that are not found.");
						}
						RenderRace(raceID, raceMapping);
						Unindent();
					}
					PopID();
				}

				RenderRemoveConfirmation();
			}

			// ---- Actions ----

			void __stdcall RenderActions() {
				const auto ui = RE::UI::GetSingleton();
				const auto isRaceMenuOpen = ui && ui->IsMenuOpen(RE::RaceSexMenu::MENU_NAME);

				BeginDisabled(!isRaceMenuOpen);
				if (Button("Generate Name", ImVec2(250, 0))) {
					// The name field must be changed from the UI thread.
					SKSE::GetTaskInterface()->AddUITask([] { UI::GenerateName(); });
				}
				ShowTooltip("Pick a random name and put it into the name field");
				EndDisabled();

				if (!isRaceMenuOpen) {
					TextColored(warningColor, "Available only while the RaceSex menu is open.");
				}
				Spacing();

				if (Button("Reload Settings", ImVec2(250, 0))) {
					capture.Stop();
					raceToRemove.reset();
					logger::info("Reloading settings..");
					Options::Load();
				}
				ShowTooltip("Reload PlayerNameRandomizer.ini");
			}
		}

		void Register() {
			if (!SKSEMenuFramework::IsInstalled()) {
				logger::info("SKSE Menu Framework is not installed, in-game menu is disabled.");
				return;
			}

			SKSEMenuFramework::SetSection("Player Name Randomizer");

			// Both registrations live as long as the game does.
			SKSEMenuFramework::AddInputEvent(OnInput);
			SKSEMenuFramework::AddEvent(OnMenuEvent, 0.0f);

			SKSEMenuFramework::AddSectionItem("Hotkeys", RenderHotkeys);
			SKSEMenuFramework::AddSectionItem("Race Mapping", RenderMapping);
			SKSEMenuFramework::AddSectionItem("Actions", RenderActions);

			logger::info("Added section to SKSE Menu Framework");
		}
	}
}
