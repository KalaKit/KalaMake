//Copyright(C) 2026 Lost Empire Entertainment
//This program comes with ABSOLUTELY NO WARRANTY.
//This is free software, and you are welcome to redistribute it under certain conditions.
//Read LICENSE.md for more information.

#pragma once

#include "core/kma_core.hpp"

namespace KalaMake::Language
{
	using KalaMake::Core::GlobalData;

	class LanguageCore
	{
	public:
		static void Compile_C_CPP(GlobalData& globalData);
		static void Compile_Java(GlobalData& globalData);
		static void Compile_Zig(GlobalData& globalData);
		static void Compile_Python(GlobalData& globalData);
		static void Compile_Rust(GlobalData& globalData);
		static void Compile_Assembly(GlobalData& globalData);
	};
}