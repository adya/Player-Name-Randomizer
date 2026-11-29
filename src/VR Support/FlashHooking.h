#pragma once

namespace PNR
{
	namespace Flash
	{
		template <typename Derived>
		struct Hook
		{
			/// Creates an ActionScript function that calls the thunk. Its userData is passed back with every call.
			static RE::GFxValue MakeFunction(RE::GFxMovie& a_movie, void* a_userData = nullptr) {
				RE::GFxValue result;
				const auto   handler = RE::make_gptr<Function>();
				a_movie.CreateFunction(&result, handler.get(), a_userData);
				return result;
			}

		private:
			/// Lets Flash call the thunk.
			class Function : public RE::GFxFunctionHandler
			{
			public:
				void Call(Params& a_params) override { Derived::thunk(a_params); }
			};
		};
	}
}
