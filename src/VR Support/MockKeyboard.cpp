#include "MockKeyboard.h"

#ifndef NDEBUG

#	include <SKSEMCP/SKSEMenuFramework.hpp>

using namespace ImGuiMCP;

// Mimics what the game does around the VR keyboard overlay:
// - initial text is the player's name at the moment of opening;
// - length is limited the same way;
// - Done renames the character through the game's ChangeName, which also closes the RaceSex menu;
// - Close leaves the name as it is;
// - both turn off the text input mode, which the name field turned on.
namespace PNR
{
	namespace MockKeyboard
	{
		namespace
		{
			SKSEMenuFramework::Model::WindowInterface* window = nullptr;

			/// The game asks for 26 characters, including the terminating one.
			char buffer[26]{};

			/// While it's on, letter keys are treated as typing and don't work as controls.
			void DisableTextInput() {
				if (const auto controls = RE::ControlMap::GetSingleton()) {
					controls->AllowTextInput(false);
				}
			}

			void Done() {
				SKSE::GetTaskInterface()->AddUITask([name = std::string(buffer)] {
					const auto ui = RE::UI::GetSingleton();
					if (const auto menu = ui ? ui->GetMenu<RE::RaceSexMenu>() : nullptr) {
						logger::info("Keyboard: Done, calling ChangeName('{}')", name);
						menu->ChangeName(name.c_str());
					}
					DisableTextInput();
				});
			}

			void Close() {
				logger::info("Keyboard: closed without Done");
				SKSE::GetTaskInterface()->AddUITask([] { DisableTextInput(); });
			}

			void __stdcall Render() {
				const auto viewport = GetMainViewport();
				SetNextWindowPos(ImVec2(viewport->Pos.x + viewport->Size.x * 0.5f, viewport->Pos.y + viewport->Size.y * 0.75f),
				                 ImGuiCond_Appearing,
				                 ImVec2(0.5f, 0.5f));
				SetNextWindowSize(ImVec2(450, 0), ImGuiCond_Appearing);

				if (Begin("Virtual Keyboard (mock)##PNR", nullptr, ImGuiWindowFlags_NoCollapse)) {
					if (IsWindowAppearing()) {
						SetKeyboardFocusHere();
					}
					InputText("##Name", buffer, sizeof(buffer));

					BeginDisabled(buffer[0] == '\0');
					if (Button("Done", ImVec2(120, 0))) {
						window->IsOpen = false;
						Done();
					}
					EndDisabled();

					SameLine();
					if (Button("Close", ImVec2(120, 0))) {
						window->IsOpen = false;
						Close();
					}
				}
				End();
			}
		}

		void Register() {
			if (!SKSEMenuFramework::IsInstalled()) {
				logger::info("SKSE Menu Framework is not installed, keyboard mock is disabled.");
				return;
			}
			window = SKSEMenuFramework::AddWindow(Render);
		}

		void Show() {
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto base = player ? player->GetActorBase() : nullptr;
			if (!base) {
				return;
			}

			logger::info("Calling ShowVirtualKeyboard with '{}'", base->fullName.c_str());
			if (window) {
				strncpy_s(buffer, base->fullName.c_str(), _TRUNCATE);
				window->IsOpen = true;
			}
		}
	}
}

#endif
