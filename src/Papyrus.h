#pragma once

namespace PNR
{
	namespace Papyrus
	{
		/// Binds the native functions of the PlayerNameRandomizer script.
		bool Register(RE::BSScript::IVirtualMachine* a_vm);

		/// Sends the PlayerNameRandomizer_HotkeysChanged mod event, so that scripts can refresh displayed keys.
		void NotifyHotkeysChanged();
	}
}
