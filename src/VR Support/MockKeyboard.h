#pragma once

#ifndef NDEBUG

// Stands in for the VR keyboard overlay in Debug builds, so that the name entry flow can be tested on a flat screen.
namespace PNR
{
	namespace MockKeyboard
	{
		void Register();

		/// Counterpart of the game's ShowVirtualKeyboard.
		void Show();
	}
}

#endif
