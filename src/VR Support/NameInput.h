#pragma once

namespace PNR
{
	/// Name entry through the field of the RaceSex menu and the VR keyboard.
	///
	/// Used on VR. Debug builds also use it on a flat screen, with a mock in place of the keyboard.
	namespace NameInput
	{
		/// Hooks the RaceSex menu to listen to its name field once it appears.
		/// On VR, also makes the game show that field instead of opening the keyboard right away.
		void Install();
	}
}
