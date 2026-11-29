#include "NameInput.h"

#include "FlashHooking.h"
#include "Patching.h"
#include "UI.h"

#ifndef NDEBUG
#	include "MockKeyboard.h"
#endif

namespace PNR
{
	namespace NameInput
	{
		namespace  // Helpers
		{
			/// Name the player had before it was replaced with the content of the name field.
			std::optional<std::string> originalName;

			RE::TESNPC* PlayerBase() {
				const auto player = RE::PlayerCharacter::GetSingleton();
				return player ? player->GetActorBase() : nullptr;
			}

			/// Name entry of the loaded menu.
			const UI::NameEntry* FindNameEntry(RE::GFxMovie& movie) {
				for (const auto& nameEntry : UI::nameEntries) {
					if (movie.IsAvailable(nameEntry.input)) {
						return &nameEntry;
					}
				}
				return nullptr;
			}

			bool IsTrue(RE::GFxValue& object, const char* member) {
				RE::GFxValue value;
				return object.GetMember(member, &value) && value.IsBool() && value.GetBool();
			}

			void ShowKeyboard(RE::GFxMovie& movie) {
#ifndef NDEBUG
				if (!REL::Module::IsVR()) {
					MockKeyboard::Show();
					return;
				}
#endif
				RE::GFxValue delegate;
				RE::GFxValue params;
				movie.CreateArray(&params);
				const std::array<RE::GFxValue, 2> args{ RE::GFxValue("ShowVirtualKeyboard"), params };
				if (!movie.GetVariable(&delegate, "_global.gfx.io.GameDelegate") || !delegate.Invoke("call", nullptr, args.data(), args.size())) {
					logger::error("Failed to show the virtual keyboard.");
				}
			}

			/// Hides the same panels as Accept does.
			void HideNameEntry(RE::GFxMovie& movie, RE::GFxValue& panels) {
				if (RE::GFxValue entry; movie.GetVariable(&entry, UI::vanilla.path) && entry.IsDisplayObject()) {
					entry.SetMember("_visible", false);
					return;
				}

				const RE::GFxValue hide(false);
				for (const auto method : { "ShowTextEntry", "ShowRacePanel", "ShowBottomBar", "ShowModeSwitcher" }) {
					panels.Invoke(method, nullptr, &hide, 1);
				}
			}
		}

		namespace  // Flash hooks
		{
			/// The name field doesn't report clicks: CLIK's TextInput dispatches "press" only when it acts as a button.
			/// So mouse events are checked against the field's bounds.
			///
			/// On VR the keyboard is requested on press, because the game itself opens it once the button is released.
			/// The mock takes over the input at once, so it has to wait for the release, or the field would never see
			/// it and would keep selecting text.
			struct OnMouse : Flash::Hook<OnMouse>
			{
				enum class Event : std::uintptr_t
				{
					kDown,
					kUp
				};

				static void Attach(RE::GFxMovieView& menu) {
					pressed = false;

					RE::GFxValue scope;
					menu.CreateObject(&scope);
					scope.SetMember("onMouseDown", MakeFunction(menu, reinterpret_cast<void*>(std::to_underlying(Event::kDown))));
					scope.SetMember("onMouseUp", MakeFunction(menu, reinterpret_cast<void*>(std::to_underlying(Event::kUp))));

					RE::GFxValue mouse;
					if (!menu.GetVariable(&mouse, "_global.Mouse") || !mouse.Invoke("addListener", nullptr, &scope, 1)) {
						logger::error("Failed to listen to the mouse.");
					}
				}

				static void thunk(RE::GFxFunctionHandler::Params& params) {
					const auto event = static_cast<Event>(reinterpret_cast<std::uintptr_t>(params.userData));
					// A release counts only when the press was also on the field.
					const auto wasPressed = std::exchange(pressed, false);
					if (event == Event::kUp && !wasPressed) {
						return;
					}

					auto&        movie = *params.movie;
					const auto   nameEntry = FindNameEntry(movie);
					RE::GFxValue entry;
					RE::GFxValue input;
					// The name entry is hidden by turning off both of these.
					if (!nameEntry || !movie.GetVariable(&entry, nameEntry->path) || !IsTrue(entry, "_visible") || !IsTrue(entry, "enabled") ||
					    !movie.GetVariable(&input, nameEntry->input)) {
						return;
					}

					std::array<RE::GFxValue, 3> point{};
					point[2] = RE::GFxValue(false);  // test against the bounding box
					RE::GFxValue hit;
					if (!movie.GetVariable(&point[0], "_root._xmouse") || !movie.GetVariable(&point[1], "_root._ymouse") ||
					    !input.Invoke("hitTest", &hit, point.data(), point.size()) || !hit.IsBool()) {
						logger::error("Failed to test whether the name field was clicked.");
						return;
					}
					if (!hit.GetBool()) {
						return;
					}

					pressed = event == Event::kDown;
					if (event == (REL::Module::IsVR() ? Event::kDown : Event::kUp)) {
						OnClick(movie, input);
					}
				}

				/// The keyboard takes its initial text from the player's name, so the field's content has to be put there first.
				static void OnClick(RE::GFxMovie& movie, RE::GFxValue& input) {
					const auto   base = PlayerBase();
					RE::GFxValue text;
					if (!base || !input.GetMember("text", &text) || !text.IsString()) {
						logger::error("Name field was clicked, but its text can't be read.");
						return;
					}

					if (!originalName) {
						originalName = base->fullName.c_str();
					}
					base->fullName = text.GetString();
					logger::info("Name field clicked. Player name '{}' temporarily replaced with '{}'", *originalName, base->fullName.c_str());

					ShowKeyboard(movie);
				}

				static inline bool pressed{ false };
			};

			/// Accept and Cancel of the name entry.
			struct OnNameChange : Flash::Hook<OnNameChange>
			{
				static void Attach(RE::GFxMovieView& menu) {
					const auto   nameEntry = FindNameEntry(menu);
					RE::GFxValue entry;
					RE::GFxValue scope;
					menu.CreateObject(&scope);
					scope.SetMember("onNameChange", MakeFunction(menu));

					const std::array<RE::GFxValue, 3> args{ RE::GFxValue("nameChange"), scope, RE::GFxValue("onNameChange") };
					if (!nameEntry || !menu.GetVariable(&entry, nameEntry->path) || !entry.Invoke("addEventListener", nullptr, args.data(), args.size())) {
						logger::error("Failed to listen to Accept and Cancel of the name entry.");
					}
				}

				static void thunk(RE::GFxFunctionHandler::Params& params) {
					RE::GFxValue changed;
					const auto   accepted = params.argCount > 0 && params.args[0].GetMember("nameChanged", &changed) &&
					                        changed.IsBool() && changed.GetBool();

					logger::info("Name entry was {}", accepted ? "accepted" : "cancelled");

					// Accepted name has already been written by the game.
					if (!accepted && originalName) {
						if (const auto base = PlayerBase()) {
							base->fullName = *originalName;
							logger::info("Restored player name '{}'", *originalName);
						}
					}
					originalName.reset();
				}
			};

			/// The game calls SetNameText from ChangeName. Renaming from the keyboard goes straight there,
			/// so unlike Accept it leaves the name entry on screen while the menu closes.
			struct OnSetNameText : Flash::Hook<OnSetNameText>
			{
				/// Keeps the menu's own SetNameText, which is replaced to learn about renames.
				static inline constexpr auto originalSetNameText = "pnrSetNameText";

				static void Attach(RE::GFxMovieView& menu) {
					RE::GFxValue panels;
					RE::GFxValue original;
					if (!menu.GetVariable(&panels, UI::panels) || !panels.GetMember("SetNameText", &original)) {
						logger::error("Failed to find SetNameText of the menu.");
						return;
					}

					panels.SetMember(originalSetNameText, original);
					panels.SetMember("SetNameText", MakeFunction(menu));
				}

				static void thunk(RE::GFxFunctionHandler::Params& params) {
					RE::GFxValue panels;
					if (!params.movie->GetVariable(&panels, UI::panels)) {
						return;
					}
					panels.Invoke(originalSetNameText, nullptr, params.args, params.argCount);

					// Only a rename that follows a click on the name field is of interest.
					if (originalName) {
						logger::info("Character was renamed, hiding the name entry");
						HideNameEntry(*params.movie, panels);
					}
				}
			};
		}

		namespace  // Attaching
		{
			/// Subscribes to the name entry as soon as it appears. A menu that already has listeners is left alone.
			void Attach(RE::GFxMovieView& menu) {
				constexpr auto attachedMember = "pnrAttached";

				const auto   nameEntry = FindNameEntry(menu);
				RE::GFxValue entry;
				if (!nameEntry || !menu.GetVariable(&entry, nameEntry->path) || !entry.IsDisplayObject() || entry.HasMember(attachedMember)) {
					return;
				}
				entry.SetMember(attachedMember, true);

				// A new menu, so whatever was remembered belongs to a previous one.
				originalName.reset();

				OnMouse::Attach(menu);
				OnNameChange::Attach(menu);
				OnSetNameText::Attach(menu);
				logger::info("Listening to the name entry at {}", nameEntry->path);
			}
		}

		namespace  // Native hooks and patches
		{
			/// The game hides the name field and opens the keyboard by calling ShowTextEntry(false) before ShowTextEntryField.
			/// This makes it pass true instead, so the field stays on screen.
			struct ShowTextEntry
			{
				static inline constexpr REL::Module::Runtime runtime{ REL::Module::Runtime::VR };
				static inline constexpr REL::Offset          relocation{ 0x8E0989 };
				// mov byte ptr [rbp-1], dil   ; stores the `false`
				// mov r8, [rbp+17h]
				static inline constexpr Signature signature{ "40 88 7D FF 4C 8B 45 17" };

				static void patch(std::uintptr_t address) {
					// mov byte ptr [rbp-1], 1
					constexpr std::array<std::uint8_t, 4> storeTrue{ 0xC6, 0x45, 0xFF, 0x01 };
					REL::safe_write(address, storeTrue.data(), storeTrue.size());
				}

				static void post_patch() { logger::info("Patched the name entry to show the name field"); }
			};

			/// The menu doesn't report when its name field is ready, so it's checked on every frame.
			struct AdvanceMovie
			{
				/// RaceSexMenu doesn't declare its own vtables, they would be taken from IMenu.
				struct Target
				{
					static inline constexpr auto VTABLE = RE::VTABLE_RaceSexMenu;
				};
				static inline constexpr std::size_t index{ 0x5 };

				static void thunk(RE::RaceSexMenu* menu, float interval, std::uint32_t currentTime) {
					func(menu, interval, currentTime);
					if (menu->uiMovie) {
						Attach(*menu->uiMovie);
					}
				}
				static inline REL::Relocation<decltype(thunk)> func;

				static void post_hook() { logger::info("Installed the name entry listener"); }
			};
		}

		namespace  // Installation
		{
			/// Release builds leave the name entry of a flat screen as it is.
			bool IsEnabled() {
#ifdef NDEBUG
				return REL::Module::IsVR();
#else
				return true;
#endif
			}
		}

		void Install() {
			if (IsEnabled()) {
				stl::install_hook<AdvanceMovie>();
				stl::install_patch<ShowTextEntry>();
			}
		}
	}
}
