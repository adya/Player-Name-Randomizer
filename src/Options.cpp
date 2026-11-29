#include "Options.h"
#include "Papyrus.h"

#include "CLIBUtil/distribution.hpp"
#include "CLIBUtil/hotkeys.hpp"
#include "CLIBUtil/simpleINI.hpp"
#include "Hotkeys.h"
#include "LookupNameDefinitions.h"

namespace PNR
{
	namespace Options
	{
		constexpr auto iniPath = R"(Data\SKSE\Plugins\PlayerNameRandomizer.ini)";

		bool General::RaceMapping::IsActive() const {
			return !definitions.empty() && std::ranges::all_of(definitions, [](const auto& definition) {
				return loadedDefinitions.contains(definition.nameDefinition);
			});
		}

		/// Loads the INI file before modifying it. Fails if the file exists, but can't be read, to not overwrite it.
		bool LoadForSaving(CSimpleIniA& ini) {
			ini.SetUnicode();
			if (ini.LoadFile(iniPath) < 0 && std::filesystem::exists(iniPath)) {
				logger::error("Failed to read {}, changes were not saved.", iniPath);
				return false;
			}
			return true;
		}

		void WriteFile(const CSimpleIniA& ini) {
			if (ini.SaveFile(iniPath) < 0) {
				logger::error("Failed to write {}, changes were not saved.", iniPath);
			}
		}

		void SaveHotkeys() {
			CSimpleIniA ini{};
			if (LoadForSaving(ini)) {
				ini.SetValue("Hotkeys", "sGenerate", Hotkeys::generate.c_str());
				ini.SetValue("Hotkeys", "sReloadSettings", Hotkeys::reloadSettings.c_str());
				WriteFile(ini);
			}
			// The hotkeys are already in effect, whether or not they could be saved.
			Papyrus::NotifyHotkeysChanged();
		}

		std::string Serialize(const std::vector<General::Mapping>& definitions) {
			std::string result;
			for (const auto& [name, male, female] : definitions) {
				if (!result.empty())
					result += ",";
				result += name;
				if (male < 100 || female < 100) {
					result += fmt::format("@{}", male);
					if (male != female)
						result += fmt::format("|{}", female);
				}
			}
			return result;
		}

		void SaveMapping(RE::FormID race) {
			const auto it = General::mapping.find(race);
			if (it == General::mapping.end())
				return;

			CSimpleIniA ini{};
			if (!LoadForSaving(ini))
				return;

			const auto& entry = it->second;
			if (entry.definitions.empty()) {
				ini.Delete("Mapping", entry.key.c_str());
				for (const auto& key : entry.shadowedKeys) {
					ini.Delete("Mapping", key.c_str());
				}
			} else {
				ini.SetValue("Mapping", entry.key.c_str(), Serialize(entry.definitions).c_str());
			}
			WriteFile(ini);
		}

		bool ReadHotkey(const CSimpleIniA& ini, const char* name, std::string& pattern, clib_util::hotkeys::KeyCombination& hotkey) {
			if (const auto rawPattern = ini.GetValue("Hotkeys", name)) {
				// An empty pattern unbinds the hotkey.
				if (hotkey.SetPattern(rawPattern)) {
					pattern = rawPattern;
					return true;
				}
				logger::error("Failed to set '{}' as a hotkey for {}, it is disabled", rawPattern, name);
			}
			return false;
		}

		/// Parses a chance given in percents.
		std::optional<std::uint8_t> ParseChance(const std::string& text) {
			const auto   trimmed = clib_util::string::trim_copy(text);
			std::uint8_t chance{};
			const auto   end = trimmed.data() + trimmed.size();
			const auto [parsedEnd, error] = std::from_chars(trimmed.data(), end, chance);
			if (error != std::errc{} || parsedEnd != end || chance > 100) {
				return std::nullopt;
			}
			return chance;
		}

		/// Parses a definition given as Name, Name@chance or Name@maleChance|femaleChance.
		std::optional<General::Mapping> ParseMapping(const std::string& rawDefinition) {
			const auto components = clib_util::string::split(rawDefinition, "@");
			if (components.empty() || components.size() > 2 || components[0].empty()) {
				return std::nullopt;
			}

			General::Mapping mapping{};
			mapping.nameDefinition = components[0];
			if (components.size() > 1) {
				const auto chances = clib_util::string::split(components[1], "|");
				if (chances.empty() || chances.size() > 2) {
					return std::nullopt;
				}
				const auto male = ParseChance(chances.front());
				const auto female = ParseChance(chances.back());
				if (!male || !female) {
					return std::nullopt;
				}
				mapping.maleChance = *male;
				mapping.femaleChance = *female;
			}
			return mapping;
		}

		void Map(const RE::TESRace* race, std::string_view key, std::string_view entry) {
			const std::string             str(entry);
			const auto                    rawDefinitions = clib_util::string::split(str, ","sv);
			std::vector<General::Mapping> mappings;
			bool                          isValid = true;

			for (auto& rawDefinition : rawDefinitions) {
				if (rawDefinition.empty())
					continue;

				const auto parsed = ParseMapping(rawDefinition);
				if (!parsed) {
					logger::warn("'{} = {}' mapping will be skipped: '{}' is not a valid definition.", key, entry, rawDefinition);
					return;
				}

				const auto& mapping = *parsed;
				if (!loadedDefinitions.contains(mapping.nameDefinition)) {
					logger::warn("'{} = {}' mapping will be skipped: '{}' Name Definition was not found.", key, entry, mapping.nameDefinition);
					isValid = false;
				}

				if (mapping.maleChance < 100 || mapping.femaleChance < 100)
					logger::info("Registering {} (M: {}%, F: {}%) for [0x{:X}] ('{}')", mapping.nameDefinition, mapping.maleChance, mapping.femaleChance, race->formID, race->GetName());
				else
					logger::info("Registering {} for [0x{:X}] ('{}')", mapping.nameDefinition, race->formID, race->GetName());
				mappings.push_back(mapping);
			}

			if (mappings.empty()) {
				logger::warn("'{} = {}' mapping will be skipped: it has no definitions.", key, entry);
				return;
			}

			// Inactive entries are kept so they can be fixed in the menu, but they never replace an active one.
			auto& raceMapping = General::mapping[race->formID];
			if (isValid || !raceMapping.IsActive()) {
				if (!raceMapping.key.empty())
					raceMapping.shadowedKeys.push_back(raceMapping.key);
				raceMapping.key = key;
				raceMapping.definitions = std::move(mappings);
			} else {
				raceMapping.shadowedKeys.emplace_back(key);
			}
		}

		void Load() {
			logger::info("{:*^30}", "OPTIONS");
			CSimpleIniA ini{};
			ini.SetUnicode();
			if (ini.LoadFile(iniPath) >= 0) {
				General::mapping.clear();
				if (const auto rawMapping = ini.GetSection("Mapping"); rawMapping && !rawMapping->empty()) {
					logger::info("Mapping:");
					if (const auto dataHandler = RE::TESDataHandler::GetSingleton(); dataHandler) {
						for (const auto& [key, entry] : *rawMapping) try {
								const auto formOrEditorID = clib_util::distribution::get_record(key.pItem);

								if (std::holds_alternative<clib_util::distribution::formid_pair>(formOrEditorID)) {
									if (auto [formID, modName] = std::get<clib_util::distribution::formid_pair>(formOrEditorID); formID) {
										if (auto race = modName ? dataHandler->LookupForm<RE::TESRace>(*formID, *modName) : RE::TESForm::LookupByID<RE::TESRace>(*formID)) {
											Map(race, key.pItem, entry);
										} else {
											logger::warn("Race [0x{:X}] doesn't exist in {}", *formID, modName.value_or("the game"));
										}
									}
								} else if (std::holds_alternative<std::string>(formOrEditorID)) {
									if (auto editorID = std::get<std::string>(formOrEditorID); !editorID.empty()) {
										if (auto race = RE::TESForm::LookupByEditorID<RE::TESRace>(editorID)) {
											Map(race, key.pItem, entry);
										} else {
											logger::warn("Race {} doesn't exist", editorID);
										}
									}
								}
							} catch (const std::exception& error) {
								logger::warn("'{} = {}' mapping will be skipped: {}", key.pItem, entry, error.what());
							}
					}
				}
				logger::info("");

				const auto manager = PNR::Hotkeys::Manager::GetSingleton();
				ReadHotkey(ini, "sGenerate", Hotkeys::generate, manager->generate);
				ReadHotkey(ini, "sReloadSettings", Hotkeys::reloadSettings, manager->reloadSettings);

			} else {
				logger::info(R"(Data\SKSE\Plugins\PlayerNameRandomizer.ini not found.)");
				logger::info("");
			}

			logger::info("Hotkeys:");
			logger::info("\tGenerate Name: {}", Hotkeys::generate);
			logger::info("\tReload Settings: {}", Hotkeys::reloadSettings);
			Papyrus::NotifyHotkeysChanged();
		}
	}
}
