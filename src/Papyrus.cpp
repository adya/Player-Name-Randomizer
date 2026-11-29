#include "Papyrus.h"

#include "Hotkeys.h"
#include "LookupNameDefinitions.h"
#include "Randomizer.h"
#include "UI.h"

namespace PNR
{
	namespace Papyrus
	{
		namespace
		{
			constexpr auto scriptName = "PlayerNameRandomizer"sv;

			RE::BSFixedString GetRandomName(RE::StaticFunctionTag*) {
				return Randomizer::Manager::GetSingleton()->MakeName().c_str();
			}

			bool GenerateName(RE::StaticFunctionTag*) {
				const auto ui = RE::UI::GetSingleton();
				if (!ui || !ui->IsMenuOpen(RE::RaceSexMenu::MENU_NAME)) {
					logger::error("GenerateName requires the RaceSex menu to be open.");
					return false;
				}

				// The name field must be changed from the UI thread.
				SKSE::GetTaskInterface()->AddUITask([] { UI::GenerateName(); });
				return true;
			}

			std::int32_t GetGenerateKey(RE::StaticFunctionTag*) {
				// Left and right Ctrl, Shift and Alt.
				static const std::set<std::uint32_t> modifiers{ 29, 157, 42, 54, 56, 184 };

				const auto& hotkey = Hotkeys::Manager::GetSingleton()->generate;
				// A rejected pattern disables the hotkey, but leaves the previous one in place.
				if (!hotkey.IsValid()) {
					return -1;
				}

				auto pattern = clib_util::string::tolower(hotkey.GetPattern());
				clib_util::string::replace_all(pattern, " "sv, ""sv);
				clib_util::string::replace_all(pattern, "num+"sv, "numplus"sv);

				std::int32_t result = -1;
				try {
					for (const auto& name : clib_util::string::split(pattern, "+")) {
						const auto key = clib_util::hotkeys::details::GetKeyByName(name);
						// The main key of a combination, or a modifier when there is nothing else.
						if (!modifiers.contains(key) || result == -1) {
							result = static_cast<std::int32_t>(key);
						}
					}
				} catch (const std::range_error&) {
					logger::error("Failed to get a key code of '{}'", pattern);
				}
				return result;
			}
		}

		void NotifyHotkeysChanged() {
			if (const auto source = SKSE::GetModCallbackEventSource()) {
				const SKSE::ModCallbackEvent event{ "PlayerNameRandomizer_HotkeysChanged", "", 0.0f, nullptr };
				source->SendEvent(&event);
			}
		}

		bool Register(RE::BSScript::IVirtualMachine* a_vm) {
			if (!a_vm) {
				return false;
			}

			a_vm->RegisterFunction("GetRandomName"sv, scriptName, GetRandomName);
			a_vm->RegisterFunction("GenerateName"sv, scriptName, GenerateName);
			a_vm->RegisterFunction("GetGenerateKey"sv, scriptName, GetGenerateKey);

			logger::info("Registered Papyrus functions");
			return true;
		}
	}
}
