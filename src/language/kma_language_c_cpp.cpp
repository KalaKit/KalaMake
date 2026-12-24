//Copyright(C) 2026 Lost Empire Entertainment
//This program comes with ABSOLUTELY NO WARRANTY.
//This is free software, and you are welcome to redistribute it under certain conditions.
//Read LICENSE.md for more information.

#include <string>
#include <vector>
#include <filesystem>
#include <atomic>
#include <mutex>
#include <thread>
#include <sstream>

#include "core_utils.hpp"
#include "log_utils.hpp"
#include "file_utils.hpp"
#include "string_utils.hpp"

#include "language/kma_language.hpp"
#include "core/kma_core.hpp"
#include "core/kma_generate.hpp"

using KalaHeaders::KalaCore::EnumToString;
using KalaHeaders::KalaCore::RemoveDuplicates;
using KalaHeaders::KalaCore::ContainsValue;

using KalaHeaders::KalaLog::Log;
using KalaHeaders::KalaLog::LogType;

using KalaHeaders::KalaFile::CreateNewDirectory;
using KalaHeaders::KalaFile::RenamePath;

using KalaHeaders::KalaString::RemoveFromString;
using KalaHeaders::KalaString::ContainsAlpha;

using KalaMake::Core::KalaMakeCore;
using KalaMake::Language::GlobalData;
using KalaMake::Core::BinaryType;
using KalaMake::Core::CompilerLauncherType;
using KalaMake::Core::CompilerType;
using KalaMake::Core::StandardType;
using KalaMake::Core::TargetType;
using KalaMake::Core::BuildType;
using KalaMake::Core::WarningLevel;
using KalaMake::Core::CustomFlag;
using KalaMake::Core::Generate;
using KalaMake::Core::CompileCommand;
using KalaMake::Core::VSCode_Launch;
using KalaMake::Core::VSCode_Task;

using std::string;
using std::string_view;
using std::vector;
using std::filesystem::path;
using std::filesystem::current_path;
using std::filesystem::relative;
using std::filesystem::weakly_canonical;
using std::filesystem::exists;
using std::filesystem::is_regular_file;
using std::filesystem::is_directory;
using std::filesystem::last_write_time;
using std::filesystem::file_time_type;
using std::filesystem::directory_iterator;
using std::filesystem::recursive_directory_iterator;
using std::min;
using std::atomic;
using std::thread;
using std::mutex;
using std::ostringstream;

#if defined(KWIN_ANY)
static bool isWindows = true;
#else
static bool isWindows = false;
#endif

constexpr string_view objFolderName = "obj";

//gcc + linux-gnu
constexpr string_view target_type_linux_gnu_gcc = "x86_64-linux-gnu-gcc";
//g++ + linux-gnu
constexpr string_view target_type_linux_gnu_gpp = "x86_64-linux-gnu-g++";
//clang/clang++/zig + linux-gnu
constexpr string_view target_type_linux_gnu_clang_zig = "x86_64-linux-gnu";

//gcc + linux-musl
constexpr string_view target_type_linux_musl_gcc = "x86_64-linux-musl-gcc";
//g++ + linux-musl
constexpr string_view target_type_linux_musl_gpp = "x86_64-linux-musl-g++";
//clang/clang++/zig + linux_musl
constexpr string_view target_type_linux_musl_clang_zig = "x86_64-linux-musl";

//gcc + windows-gnu
constexpr string_view target_type_win_gnu_gcc = "x86_64-w64-mingw32-gcc";
//g++ + windows-gnu
constexpr string_view target_type_win_gnu_gpp = "x86_64-w64-mingw32-g++";
//clang/clang++/zig + windows-gnu
constexpr string_view target_type_win_gnu_clang_zig = "x86_64-windows-gnu";

//clang/clang++ + windows-msvc
constexpr string_view target_type_win_msvc_clang = "x86_64-pc-windows-msvc";
//zig + windows-msvc
constexpr string_view target_type_win_msvc_zig = "x86_64-windows-msvc";

static vector<CompileCommand> commands{};

static file_time_type kmakeTime{};

static void PreCheck(GlobalData& globalData);

static void Compile_Final(const GlobalData& globalData);

static void GenerateSteps(const GlobalData& globalData)
{
	bool canGenerateCompComm = ContainsValue(globalData.targetProfile.customFlags, CustomFlag::EXPORT_COMPILE_COMMANDS);
	bool canGenerateVSCodeSln = ContainsValue(globalData.targetProfile.customFlags, CustomFlag::EXPORT_VSCODE_SLN);

	if (canGenerateCompComm)
	{
		path projectFileDir = globalData.projectFile.parent_path();

		Generate::GenerateCompileCommands(commands);

		if (canGenerateVSCodeSln) Log::Print(" ", true);
	}
	if (canGenerateVSCodeSln)
	{
		path relativeBuildPath = relative(globalData.targetProfile.buildPath, current_path());
		path programPath = relativeBuildPath / globalData.targetProfile.binaryName;

		VSCode_Launch launch
		{
			.name = globalData.targetProfile.profileName,
			.type = isWindows ? "cppvsdbg" : "cppdbg",
			.program = "${workspaceFolder}/" + programPath.string()
		};

		VSCode_Task task
		{
			.label = globalData.targetProfile.profileName,
			.projectFile = globalData.projectFile.string()
		};

		Generate::GenerateVSCodeSolution(
			globalData.targetProfile.binaryType == BinaryType::EXECUTABLE,
			launch,
			task);
	}

	if (canGenerateCompComm
		|| canGenerateVSCodeSln)
	{
		Log::Print("===========================================================================\n", true);
	}
}

namespace KalaMake::Language
{
	void LanguageCore::Compile_C_CPP(GlobalData& globalData)
	{
		commands.clear();

		PreCheck(globalData);
		Compile_Final(globalData);
	}
}

void PreCheck(GlobalData& globalData)
{
	//
	// ENSURE REQUIRED FIELDS ARE NOT MISSING
	//

    if (globalData.targetProfile.standard == StandardType::INVALID)
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_C_CPP",
			"Field 'standard' must be assigned in C and C++!");
    }
	if (globalData.targetProfile.buildType == BuildType::INVALID)
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_C_CPP",
			"Field 'buildtype' must be assigned in C and C++!");
    }
	if (globalData.targetProfile.targetType == TargetType::INVALID)
	{
#if defined(KWIN_ANY)
		globalData.targetProfile.targetType = TargetType::WINDOWS_MSVC;
#else
		globalData.targetProfile.targetType = TargetType::LINUX_GNU;
#endif
	}

    //
    // ENSURE UNSUPPORTED FIELDS ARE NOT USED
    //

	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::PACKAGE_JAR))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_C_CPP",
			"Custom flag 'package-jar' is not supported in C and C++!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::JAVA_WIN_CONSOLE))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_C_CPP",
			"Custom flag 'java-win-console' is not supported in C and C++!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::EXPORT_JAVA_SLN))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_C_CPP",
			"Custom flag 'export-java-sln' is not supported in C and C++!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::PYTHON_ONE_FILE))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_C_CPP",
			"Custom flag 'python-one-file' is not supported in C and C++!");
	}

	//
	// VERIFY COMPILER LOGIC
	//

	string_view compilerStr{};
	string _ = EnumToString(
		globalData.targetProfile.compiler,
		KalaMakeCore::GetCompilerTypes(),
		compilerStr);

	string_view targetTypeStr{};
	_ = EnumToString(
		globalData.targetProfile.targetType,
		KalaMakeCore::GetTargetTypes(),
		targetTypeStr);

#if defined(KWIN_ANY)
	auto has_env = [](string_view env) -> bool
		{
			char* envName{};
			size_t envLen{};
			string envStr(env);

			if (_dupenv_s(&envName, &envLen, envStr.c_str()) != 0
				|| !envName
				|| !*envName)
			{
				free(envName);
				return false;
			}

			free(envName);
			return true;
		};

	if (globalData.targetProfile.compiler == CompilerType::CL
		&& (!has_env("INCLUDE")
		|| !has_env("LIB")))
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_C_CPP",
			"Compiler '" + string(compilerStr) + "' requires to use vcvars64.bat or vcvarsall.bat before it can be used with KalaMake!");
	}

#else
	if (globalData.targetProfile.compiler == CompilerType::CL
		|| globalData.targetProfile.compiler == CompilerType::CLANG_CL)
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_C_CPP",
			"MSVC compiler '" + string(compilerStr) + "' is not allowed on Linux!");
	}
#endif
	
    if (globalData.targetProfile.binaryType == BinaryType::OBJECT
        && !globalData.targetProfile.links.empty())
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_C_CPP",
			"Links are not allowed for object output!");
    }

	//
	// FILTER OUT BAD SOURCE FILES 
	//

	StandardType standard = globalData.targetProfile.standard;
	bool isCLanguage =
		standard == StandardType::C_89
		|| standard == StandardType::C_99
		|| standard == StandardType::C_11
		|| standard == StandardType::C_17
		|| standard == StandardType::C_23;

	bool isCPPLanguage =
		standard == StandardType::CPP_14
		|| standard == StandardType::CPP_17
		|| standard == StandardType::CPP_20
		|| standard == StandardType::CPP_23
		|| standard == StandardType::CPP_26;

	auto should_exclude = [](const path& target) -> bool
		{
			return (target.string().starts_with('!'));
		};

	auto should_remove = [
		isCLanguage, 
		isCPPLanguage](
		const path& target) -> bool
		{
			if (!exists(target)
				|| is_directory(target)
				|| !is_regular_file(target)
				|| !target.has_extension())
			{
				return true;
			}

			if (!isCLanguage
				&& !isCPPLanguage)
			{
				return true;
			}

			string ext = target.extension().string();

			if (isCLanguage)
			{
				if (ext != ".c"
					&& ext != ".o"
					&& ext != ".obj")
				{
					return true;
				}
			}
			if (isCPPLanguage)
			{
				if (ext != ".c"
					&& ext != ".cpp"
					&& ext != ".cc"
					&& ext != ".cxx"
					&& ext != ".o"
					&& ext != ".obj")
				{
					return true;
				}
			}

			return false;
		};

	bool foundInvalid{};
	vector<path>& sources = globalData.targetProfile.sources;
	vector<path> exclusions{};
	vector<path> finalSources{};

	for (const auto& target : sources)
	{
		if (should_exclude(target))
		{
			string withoutExclamation = target.string().substr(1);

			auto itMatch = find(
				sources.begin(),
				sources.end(),
				path((withoutExclamation)));

			if (itMatch == sources.end())
			{
				withoutExclamation = (current_path() / withoutExclamation).string();

				itMatch = find(
					sources.begin(),
					sources.end(),
					path((withoutExclamation)));

				if (itMatch == sources.end())
				{
					KalaMakeCore::ForceClose(
						"LANGUAGE_C_CPP",
						"Cannot ignore target '" + target.string() + "' if it hasn't already been added to sources list!");
				}
			}

			exclusions.push_back(withoutExclamation);

			Log::Print(
				"Ignoring excluded source script path '" + (*itMatch).string() + "'.",
				"LANGUAGE_C_CPP",
				LogType::LOG_INFO,
				0,
				true);

			foundInvalid = true;
			continue;
		}
		if (should_remove(target))
		{
			Log::Print(
				"Ignoring invalid source script path '" + target.string() + "'",
				"LANGUAGE_C_CPP",
				LogType::LOG_INFO,
				0,
				true);

			foundInvalid = true;
			continue;
		}

		path canonicalPath = weakly_canonical(target);
		if (!exists(canonicalPath))
		{
			Log::Print(
				"Ignoring non-existing source script path '" + target.string() + "'",
				"LANGUAGE_C_CPP",
				LogType::LOG_INFO,
				0,
				true);

			foundInvalid = true;
			continue;
		}
		if (!is_regular_file(canonicalPath))
		{
			Log::Print(
				"Ignoring non-file source script path '" + target.string() + "'",
				"LANGUAGE_C_CPP",
				LogType::LOG_INFO,
				0,
				true);

			foundInvalid = true;
			continue;
		}
		
		if (globalData.targetProfile.binaryType == BinaryType::OBJECT
			&& (target.extension() == ".obj"
			|| target.extension() == ".o"))
		{
			KalaMakeCore::ForceClose(
				"LANGUAGE_C_CPP",
				"Cannot add object files to object binary!");
		}

		finalSources.push_back(target);
	}

	if (finalSources.empty())
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_C_CPP",
			"No sources were remaining after cleaning source scripts list!");
	}

	if (foundInvalid) 
	{
		if (!exclusions.empty())
		{
			finalSources.erase(
				remove_if(
					finalSources.begin(),
					finalSources.end(),
					[&exclusions](const path& p)
					{
						return find(exclusions.begin(), exclusions.end(), p) != exclusions.end();
					}),
				finalSources.end());
		}

		globalData.targetProfile.sources = std::move(finalSources);

		Log::Print("\n===========================================================================\n", true);
	}
}

void Compile_Final(const GlobalData& globalData)
{
	bool isMSVC = 
		globalData.targetProfile.compiler == CompilerType::CL
		|| globalData.targetProfile.compiler == CompilerType::CLANG_CL;

	string frontArg = isMSVC
		? "/"
		: "-";

	//
	// PRE BUILD ACTIONS
	//

	if (!globalData.targetProfile.preBuildActions.empty())
	{
		Log::Print(
			"Starting to run pre build actions.",
			"LANGUAGE_C_CPP",
			LogType::LOG_INFO,
			0,
			true);

		for (const auto& a : globalData.targetProfile.preBuildActions)
		{
			Log::Print("\naction: " + a);

			if (system(a.c_str()) != 0)
			{
				KalaMakeCore::ForceClose(
					"LANGUAGE_C_CPP",
					"Failed to run pre build action '" + a + "'!");
			}
		}

		Log::Print(" ", true);

		Log::Print(
			"Finished all pre build actions!",
			"LANGUAGE_C_CPP",
			LogType::LOG_SUCCESS,
			0,
			true);

		Log::Print("\n===========================================================================\n", true);
	}

	//
	// COMPILE
	//
	
	vector<size_t> objIndices{};

	auto compile = [
		&isMSVC,
		&frontArg,
		&globalData,
		&objIndices]() -> vector<path>
		{
			string command{};

			//set compiler launcher

			if (globalData.targetProfile.compilerLauncher != CompilerLauncherType::INVALID)
			{
				string_view compilerLauncher{};
				string _ = EnumToString(globalData.targetProfile.compilerLauncher, KalaMakeCore::GetCompilerLauncherTypes(), compilerLauncher);

				command += string(compilerLauncher) + " ";
			}

			//set compiler

			string_view compiler{};
			string targetTriple{};

			string _ = EnumToString(globalData.targetProfile.compiler, KalaMakeCore::GetCompilerTypes(), compiler);

			if (globalData.targetProfile.targetType == TargetType::LINUX_GNU)
			{
				if (compiler == "gcc")      compiler = target_type_linux_gnu_gcc;
				else if (compiler == "g++") compiler = target_type_linux_gnu_gpp;
				else                        targetTriple = target_type_linux_gnu_clang_zig;
			}
			else if (globalData.targetProfile.targetType == TargetType::LINUX_MUSL)
			{
				if (compiler == "gcc")      compiler = target_type_linux_musl_gcc;
				else if (compiler == "g++") compiler = target_type_linux_musl_gpp;
				else                        targetTriple = target_type_linux_musl_clang_zig;
			}
			else if (globalData.targetProfile.targetType == TargetType::WINDOWS_GNU)
			{
				if (compiler == "gcc")      compiler = target_type_win_gnu_gcc;
				else if (compiler == "g++") compiler = target_type_win_gnu_gpp;
				else                        targetTriple = target_type_win_gnu_clang_zig;
			}
			else
			{
				if (compiler == "clang"
					|| compiler == "clang++")
				{
					targetTriple = target_type_win_msvc_clang;
				}
				else targetTriple = target_type_win_msvc_zig;
			}

			command += string(compiler);

			if (compiler == "zig")
			{
				StandardType standardType = globalData.targetProfile.standard;

				if (standardType == StandardType::C_89
					|| standardType == StandardType::C_99
					|| standardType == StandardType::C_11
					|| standardType == StandardType::C_17
					|| standardType == StandardType::C_23)
				{
					command += " cc";
				}
				else if (standardType == StandardType::CPP_14
					|| standardType == StandardType::CPP_17
					|| standardType == StandardType::CPP_20
					|| standardType == StandardType::CPP_23
					|| standardType == StandardType::CPP_26)
				{
					command += " c++";
				}
			}

			//-target only for clang/clang++/zig
			if (!targetTriple.empty()) command += " -target " + targetTriple;

			//set standard

			string_view standard{};
			_ = EnumToString(globalData.targetProfile.standard, KalaMakeCore::GetStandardTypes(), standard);

            if (!standard.starts_with("c"))
            {
				KalaMakeCore::ForceClose(
					"LANGUAGE_C_CPP",
					"Unsupported standard type '" + string(standard) + "' was passed to C/C++ compiler!");
            }

			string standardArg = isMSVC
				? frontArg + "std:"
				: frontArg + "std=";

			command += " " + standardArg + string(standard);

			//set compile flags and warning level

			vector<string> finalFlags = globalData.targetProfile.compileFlags;

#if defined(KWIN_ANY)
			string runtimeFlag{};

			if (isMSVC)
			{
				runtimeFlag = ContainsValue(
					globalData.targetProfile.customFlags, 
					CustomFlag::MSVC_STATIC_RUNTIME) ? "MT" : "MD";
				
				finalFlags.push_back(globalData.targetProfile.buildType == KalaMake::Core::BuildType::DEBUG
					? runtimeFlag + "d"
					: runtimeFlag);
			}
			else
			{
				runtimeFlag = ContainsValue(
					globalData.targetProfile.customFlags, 
					CustomFlag::MSVC_STATIC_RUNTIME) ? "fms-runtime-lib=static" : "fms-runtime-lib=dll";

				finalFlags.push_back(runtimeFlag);
			}
#endif

			//always enable exceptions for msvc
			if (isMSVC) finalFlags.push_back("EHsc");

			if (ContainsValue(
				globalData.targetProfile.customFlags, 
				CustomFlag::WARNINGS_AS_ERRORS))
			{
				if (isMSVC) finalFlags.push_back("WX");
				else        finalFlags.push_back("Werror");
			}

			//always use NDEBUG for release, minsizerel and reldebug
			if (globalData.targetProfile.buildType != BuildType::DEBUG)
			{
				finalFlags.push_back("DNDEBUG");
			}

			bool generateSymbols = ContainsValue(
				globalData.targetProfile.customFlags,
				CustomFlag::GENERATE_SYMBOLS)
				|| globalData.targetProfile.binaryType == BinaryType::OBJECT;

			switch (globalData.targetProfile.buildType)
			{
			case BuildType::DEBUG:
			{
				if (isMSVC)
				{
					finalFlags.push_back("Zi"); //generate full debugging info
					finalFlags.push_back("Od"); //turn off all code optimizations
				}
				else
				{
					finalFlags.push_back("g"); //full symbols for GCC, CLang and Zig
#if defined(KWIN_ANY)
					finalFlags.push_back("gcodeview"); //generate Microsoft format debug data
#endif
					finalFlags.push_back("fno-omit-frame-pointer"); //allows to trace the exact function and script line that caused an error
					finalFlags.push_back("O0"); //turn off all code optimizations
				}
				break;
			}
			case BuildType::RELDEBUG:
			{
				if (isMSVC)
				{
					finalFlags.push_back("Zi"); //generate full debugging info
					finalFlags.push_back("O2"); //full speed optimization
					finalFlags.push_back("Oy-"); //force MSVC to preseve stack frame structures
				}
				else
				{
					finalFlags.push_back("g"); //full symbols for GCC, CLang and Zig
#if defined(KWIN_ANY)
					finalFlags.push_back("gcodeview"); //generate Microsoft format debug data
#endif
					finalFlags.push_back("fno-omit-frame-pointer"); //allows to trace the exact function and script line that caused an error
					finalFlags.push_back("O2"); //full speed optimization
				}
				break;
			}
			case BuildType::RELEASE:
			{
				if (isMSVC)
				{
					if (generateSymbols) finalFlags.push_back("Zi"); //generate full debugging info
					finalFlags.push_back("O2"); //full speed optimization
					if (generateSymbols) finalFlags.push_back("Oy-"); //force MSVC to preseve stack frame structures
				}
				else
				{
					if (generateSymbols)
					{
						finalFlags.push_back("g"); //full symbols for GCC, CLang and Zig
#if defined(KWIN_ANY)
						finalFlags.push_back("gcodeview"); //generate Microsoft format debug data
#endif
						finalFlags.push_back("fno-omit-frame-pointer"); //allows to trace the exact function and script line that caused an error
					}
					finalFlags.push_back("O2"); //full speed optimization
				}
				break;
			}
			case BuildType::MINSIZEREL:
			{
				if (isMSVC)
				{
					if (generateSymbols) finalFlags.push_back("Zi"); //generate full debugging info
					finalFlags.push_back("O1"); //size optimization
					if (generateSymbols) finalFlags.push_back("Oy-"); //force MSVC to preseve stack frame structures
				}
				else
				{
					if (generateSymbols)
					{
						finalFlags.push_back("g"); //full symbols for GCC, CLang and Zig
#if defined(KWIN_ANY)
						finalFlags.push_back("gcodeview"); //generate Microsoft format debug data
#endif
						finalFlags.push_back("fno-omit-frame-pointer"); //allows to trace the exact function and script line that caused an error
					}
					finalFlags.push_back("Os"); //size optimization
				}
				break;
			}

			default: break;
			}

			switch (globalData.targetProfile.warningLevel)
			{
			case WarningLevel::TYPE_BASIC:
			{
				if (isMSVC) finalFlags.push_back("W1");
				else        finalFlags.push_back("Wall");
				break;
			}
			case WarningLevel::TYPE_NORMAL:
			{
				if (isMSVC) finalFlags.push_back("W3");
				else
				{
					finalFlags.push_back("Wall");
					finalFlags.push_back("Wextra");
				}
				break;
			}
			case WarningLevel::TYPE_STRONG:
			{
				if (isMSVC) finalFlags.push_back("W4");
				else
				{
					finalFlags.push_back("Wall");
					finalFlags.push_back("Wextra");
					finalFlags.push_back("Wpedantic");
				}
				break;
			}
			case WarningLevel::TYPE_STRICT:
			{
				if (isMSVC)
				{
					finalFlags.push_back("W4");
					finalFlags.push_back("permissive-");
				}
				else
				{
					finalFlags.push_back("Wall");
					finalFlags.push_back("Wextra");
					finalFlags.push_back("Wpedantic");
					finalFlags.push_back("Wconversion");
					finalFlags.push_back("Wsign-conversion");
				}
				break;
			}
			case WarningLevel::TYPE_ALL:
			{
				if (isMSVC) finalFlags.push_back("Wall");
				else if (globalData.targetProfile.compiler == CompilerType::CLANG
						|| globalData.targetProfile.compiler == CompilerType::CLANGPP
						|| globalData.targetProfile.compiler == CompilerType::ZIG)
				{
					finalFlags.push_back("Weverything");
				}
				else
				{
					finalFlags.push_back("Wall");
					finalFlags.push_back("Wextra");
					finalFlags.push_back("Wpedantic");
					finalFlags.push_back("Wconversion");
					finalFlags.push_back("Wsign-conversion");
				}
				break;
			}

			default: break;
			}

			RemoveDuplicates(finalFlags);
			for (const auto& f : finalFlags)
			{
				command += " " + frontArg + f;
			}

			//set defines

			string defineArg = frontArg + "D";

			for (const auto& d : globalData.targetProfile.defines)
			{
				command += " " + defineArg + d;
			}

			//set headers

			if (!globalData.targetProfile.headers.empty())
			{
				for (const auto& h : globalData.targetProfile.headers)
				{
					command += " " + frontArg + "I\"" + h.string() + "\"";
				}
			}

			//compile

			path buildPath = globalData.targetProfile.binaryType == BinaryType::OBJECT
				? globalData.targetProfile.buildPath
				: globalData.targetProfile.buildPath / objFolderName;

			if (!exists(buildPath))
			{
				string errorMsg = CreateNewDirectory(buildPath);
				if (!errorMsg.empty())
				{
					KalaMakeCore::ForceClose(
						"LANGUAGE_C_CPP",
						"Failed to create new obj dir for compilation! Reason: " + errorMsg);
				}
			}

			string binaryName = globalData.targetProfile.binaryName;

			string extension = isMSVC
				? ".obj"
				: ".o";

			//compile-time shared flag for object file
			if (!isMSVC
				&& !isWindows
				&& globalData.targetProfile.binaryType == BinaryType::SHARED)
			{
				command += " -fPIC";
			}

			command += " " + frontArg + "c";
			string objFront = isMSVC
				? "/Fo:"
				: "-o";

			vector<path> compiledObj{};
			mutex m_compiledObj;

			kmakeTime = last_write_time(globalData.projectFile);
			file_time_type newestHeaderTime = file_time_type::min();
			for (const auto& dir : globalData.targetProfile.headers)
			{
				for (const auto& entry : recursive_directory_iterator(dir))
				{
					if (!entry.is_regular_file()) continue;

					const path& p = entry.path();
					const path& ext = p.extension();

					if (ext == ".h"
						|| ext == ".hpp")
					{
						newestHeaderTime = max(
							newestHeaderTime,
							last_write_time(p));
					}
				}
			}

			auto needs_compile = [&newestHeaderTime](
				const path& source,
				const path& object
				) -> bool
				{
					if (!exists(object)) return true;

					const file_time_type objTime = last_write_time(object);
					const file_time_type srcTime = last_write_time(source);

					return objTime < kmakeTime
						|| objTime < srcTime
						|| objTime < newestHeaderTime;
				};

			auto generate = [
				&globalData,
				&buildPath,
				&extension,
				&command,
				&objFront]() -> void
				{
					if (ContainsValue(globalData.targetProfile.customFlags,CustomFlag::EXPORT_COMPILE_COMMANDS))
					{
						path fullBuildPath = buildPath.is_absolute()
							? buildPath
							: current_path() / buildPath;

						for (size_t i = 0; i < globalData.targetProfile.sources.size(); i++)
						{
							const path& s = globalData.targetProfile.sources[i];

							path objPath = fullBuildPath / (s.stem().string() + extension);
							
							string perFileCommand = command;

							perFileCommand += " \"" + s.string() + "\"";
							perFileCommand += " " + objFront + " \"" + objPath.string() + "\"";

							string rfs{};
							string _ = RemoveFromString(perFileCommand, "\"", rfs, true);

							commands.push_back(
							{
								.dir = globalData.projectFile.parent_path(),
								.command = rfs,
								.file = s,
								.output = objPath.string()
							});
						}
					}

					GenerateSteps(globalData);
				};

			auto compile = [
				&globalData,
				&buildPath,
				&extension,
				&command,
				&objFront,
				needs_compile,
				&compiledObj,
				&m_compiledObj]
				(int targetIndex) -> void
				{
					const path& s = globalData.targetProfile.sources[targetIndex];

					path objPath = buildPath / (s.stem().string() + extension);
					
					string perFileCommand = command;

					perFileCommand += " \"" + s.string() + "\"";
					perFileCommand += " " + objFront + " \"" + objPath.string() + "\"";

					if (needs_compile(s, objPath))
					{
						Log::Print(
							"Starting to compile via '" + perFileCommand + "'.",
							"LANGUAGE_C_CPP",
							LogType::LOG_INFO,
							0,
							true);
							
						if (system(perFileCommand.c_str()) != 0)
						{
							KalaMakeCore::ForceClose(
								"LANGUAGE_C_CPP",
								"Failed to compile object file '" + objPath.string() + "'!");
						}
					}
					else
					{
						Log::Print(
							"Skipping compilation of object file '" + objPath.string() + "' because it is newer than its source and header files.\n",
							"LANGUAGE_C_CPP",
							LogType::LOG_INFO,
							0,
							true);
					}

					m_compiledObj.lock();
					compiledObj.push_back(objPath);
					m_compiledObj.unlock();
				};

			generate();
			
			vector<size_t> sourceIndices{};
			
			for (size_t i = 0; i < globalData.targetProfile.sources.size(); ++i)
			{
				const path& source = globalData.targetProfile.sources[i];
				string ext = source.extension().string();
				
				if (ext != ".o"
					&& ext != ".obj")
				{
					sourceIndices.push_back(i);
				}
				else objIndices.push_back(i);
			}

			if (sourceIndices.size() == 1) compile(sourceIndices[0]);
			else
			{
				u16 max_jobs = min(
					scast<size_t>(globalData.targetProfile.jobs), 
					sourceIndices.size());

				atomic<int> next{};
				vector<thread> workers{};

				for (u16 i = 0; i < max_jobs; ++i)
				{
					workers.emplace_back([
						&next, 
						&sourceIndices,
						compile] 
						{
							while (true)
							{
								int idx = next++;

								if (scast<size_t>(idx) >= sourceIndices.size()) break;

								compile(sourceIndices[idx]);
							}
						});
				}

				for (auto& w : workers) w.join();
			}

			return compiledObj;
		};

	//
	// LINK
	//

	auto link = [&isMSVC, &globalData, &frontArg](const vector<path>& objFiles) -> void
		{
			string sharedArg = globalData.targetProfile.binaryType == BinaryType::SHARED
				? (isMSVC ? "/LD" : "-shared")
				: string{};

			string command{};

			//set compiler launcher

			if (globalData.targetProfile.compilerLauncher != CompilerLauncherType::INVALID
				&& globalData.targetProfile.binaryType != BinaryType::STATIC)
			{
				string_view compilerLauncher{};
				string _ = EnumToString(globalData.targetProfile.compilerLauncher, KalaMakeCore::GetCompilerLauncherTypes(), compilerLauncher);

				command += string(compilerLauncher) + " ";
			}

			//set compiler

			string compiler{};
			string targetTriple{};

			if (globalData.targetProfile.binaryType == BinaryType::EXECUTABLE
				|| globalData.targetProfile.binaryType == BinaryType::SHARED)
			{
				string_view nonStaticCompiler{};
				string _ = EnumToString(globalData.targetProfile.compiler, KalaMakeCore::GetCompilerTypes(), nonStaticCompiler);

				if (globalData.targetProfile.targetType == TargetType::LINUX_GNU)
				{
					if (nonStaticCompiler == "gcc")      compiler = target_type_linux_gnu_gcc;
					else if (nonStaticCompiler == "g++") compiler = target_type_linux_gnu_gpp;
					else
					{
						compiler = nonStaticCompiler;
						targetTriple = target_type_linux_gnu_clang_zig;
					}
				}
				else if (globalData.targetProfile.targetType == TargetType::LINUX_MUSL)
				{
					if (nonStaticCompiler == "gcc")      compiler = target_type_linux_musl_gcc;
					else if (nonStaticCompiler == "g++") compiler = target_type_linux_musl_gpp;
					else
					{
						compiler = nonStaticCompiler;
						targetTriple = target_type_linux_musl_clang_zig;
					}
				}
				else if (globalData.targetProfile.targetType == TargetType::WINDOWS_GNU)
				{
					if (nonStaticCompiler == "gcc")      compiler = target_type_win_gnu_gcc;
					else if (nonStaticCompiler == "g++") compiler = target_type_win_gnu_gpp;
					else
					{
						compiler = nonStaticCompiler;
						targetTriple = target_type_win_gnu_clang_zig;
					}
				}
				else
				{
					compiler = nonStaticCompiler;
					if (compiler == "clang"
						|| compiler == "clang++")
					{
						targetTriple = target_type_win_msvc_clang;
					}
					else targetTriple = target_type_win_msvc_zig;
				}
			}
			else
			{
#if defined(KWIN_ANY)
				if (globalData.targetProfile.targetType != TargetType::WINDOWS_MSVC)
				{
					compiler = "ar rcs";
				}
				else compiler = "lib";
#else
				compiler = "ar rcs";
#endif
			}

			command += compiler;
			
			if (compiler == "zig")
			{
				StandardType standardType = globalData.targetProfile.standard;

				if (standardType == StandardType::C_89
					|| standardType == StandardType::C_99
					|| standardType == StandardType::C_11
					|| standardType == StandardType::C_17
					|| standardType == StandardType::C_23)
				{
					command += " cc";
				}
				else if (standardType == StandardType::CPP_14
					|| standardType == StandardType::CPP_17
					|| standardType == StandardType::CPP_20
					|| standardType == StandardType::CPP_23
					|| standardType == StandardType::CPP_26)
				{
					command += " c++";
				}
			}

			if (!isWindows
				&& globalData.targetProfile.targetType == TargetType::WINDOWS_GNU
				&& (globalData.targetProfile.compiler == CompilerType::CLANG
				|| globalData.targetProfile.compiler == CompilerType::CLANGPP)
				&& (globalData.targetProfile.binaryType == BinaryType::EXECUTABLE
				|| globalData.targetProfile.binaryType == BinaryType::SHARED))
			{
				command += " -fuse-ld=lld";
			}

			//-target only for clang/clang++/zig
			if (!targetTriple.empty()) command += " -target " + targetTriple;

			//set output

			string outputArgFront{};
			string outputArg{};

			if (globalData.targetProfile.binaryType == BinaryType::EXECUTABLE
				|| globalData.targetProfile.binaryType == BinaryType::SHARED)
			{
				//link-time shared flag for output
				outputArgFront = globalData.targetProfile.binaryType == BinaryType::SHARED
					? (isMSVC ? "/LD " : "-shared " )
					: string{};

				outputArg = isMSVC
					? "/Fe:"
					: "-o ";
			}
			else
			{
				if (compiler == "lib") outputArg = "/OUT:";
			}

			path buildPath = globalData.targetProfile.buildPath;
			string binaryName = globalData.targetProfile.binaryName;

			string extension{};
			if (globalData.targetProfile.binaryType == BinaryType::EXECUTABLE)
			{
				if (!isWindows
					&& globalData.targetProfile.targetType != TargetType::WINDOWS_GNU)
				{
					command += " -Wl,-rpath,\\$ORIGIN";
				}

				if ((!isWindows
					&& globalData.targetProfile.targetType == TargetType::INVALID)
					|| globalData.targetProfile.targetType == TargetType::LINUX_GNU
					|| globalData.targetProfile.targetType == TargetType::LINUX_MUSL)
				{
					
					if (binaryName.ends_with(".exe")) binaryName.resize(binaryName.size() - 4);
				}
				else
				{
					if (!binaryName.ends_with(".exe")) extension = ".exe";
				}
			}
			else if (globalData.targetProfile.binaryType == BinaryType::OBJECT)
			{
                //empty because object files are already handled separately anyway
			}
			else if (globalData.targetProfile.binaryType == BinaryType::SHARED)
			{
				if ((!isWindows
					&& globalData.targetProfile.targetType == TargetType::INVALID)
					|| globalData.targetProfile.targetType == TargetType::LINUX_GNU
					|| globalData.targetProfile.targetType == TargetType::LINUX_MUSL)
				{
					if (!binaryName.starts_with("lib")) binaryName = "lib" + binaryName;
					if (!binaryName.ends_with(".so")) extension = ".so";
				}
				else
				{
					if (!binaryName.ends_with(".dll")) extension = ".dll";
				}

				if (isWindows
					&& (globalData.targetProfile.compiler == CompilerType::GCC
					|| globalData.targetProfile.compiler == CompilerType::GPP))
				{
					command += " -Wl,--out-implib," + (buildPath / (binaryName + ".lib")).string();
				}
			}
			else if (globalData.targetProfile.binaryType == BinaryType::STATIC)
			{
				if ((!isWindows
					&& globalData.targetProfile.targetType == TargetType::INVALID)
					|| globalData.targetProfile.targetType == TargetType::LINUX_GNU
					|| globalData.targetProfile.targetType == TargetType::LINUX_MUSL)
				{
					if (!binaryName.starts_with("lib")) binaryName = "lib" + binaryName;
					if (!binaryName.ends_with(".a")) extension = ".a";
				}
				else
				{
					if (!binaryName.ends_with(".lib")) extension = ".lib";
				}
			}

			path outputPath = path(buildPath / string(binaryName + extension));

			command += " " + outputArgFront + outputArg + "\"" + outputPath.string() + "\"";

			//add object files
			
			for (const auto& o : objFiles)
			{
				command += " \"" + o.string() + "\"";
			}

			//set links

			if (!globalData.targetProfile.links.empty())
			{
				for (const path& l : globalData.targetProfile.links)
				{
					if (is_directory(l))
					{
						if (isMSVC) command += " /LIBPATH:\"" + l.string() + "\"";
						else        command += " -L\"" + l.string() + "\"";
					}
					else if (l.has_extension())
					{
						if (ContainsAlpha(l.extension().string())) command += " \"" + l.string() + "\"";
						else
						{
							if (isMSVC) command += " " + l.string() + ".lib";
							else        command += " -l" + l.string();
						}
					}
					else
					{
						if (isMSVC) command += " " + l.string() + ".lib";
						else        command += " -l" + l.string();
					}
				}
			}

			//set link flags

			vector<string> finalFlags = globalData.targetProfile.linkFlags;

			if (globalData.targetProfile.binaryType != BinaryType::STATIC)
			{
				if (isMSVC)
				{
					if (globalData.targetProfile.buildType == KalaMake::Core::BuildType::DEBUG
						|| globalData.targetProfile.buildType == KalaMake::Core::BuildType::RELDEBUG
						|| ContainsValue(globalData.targetProfile.customFlags, CustomFlag::GENERATE_SYMBOLS))
					{
						finalFlags.push_back("DEBUG");
					}
					else finalFlags.push_back("RELEASE");
				}
				else
				{
					if (globalData.targetProfile.buildType == KalaMake::Core::BuildType::DEBUG
						|| globalData.targetProfile.buildType == KalaMake::Core::BuildType::RELDEBUG
						|| ContainsValue(globalData.targetProfile.customFlags, CustomFlag::GENERATE_SYMBOLS))
					{
						finalFlags.push_back("g");

						if (globalData.targetProfile.targetType == TargetType::LINUX_GNU
							|| globalData.targetProfile.targetType == TargetType::LINUX_MUSL)
						{
							finalFlags.push_back("rdynamic");
						}
					}
				}
			}

#if defined(KWIN_ANY)
			if (globalData.targetProfile.binaryType == BinaryType::EXECUTABLE
				&& ContainsValue(globalData.targetProfile.customFlags, CustomFlag::NO_CONSOLE))
			{
				if (isMSVC)
				{
					finalFlags.push_back("SUBSYSTEM:WINDOWS");
					finalFlags.push_back("ENTRY:mainCRTStartup");
				}
				else finalFlags.push_back("Wl,-subsystem:windows,-entry:mainCRTStartup");
			}
#endif

			if (isMSVC
				&& !finalFlags.empty())
			{
				finalFlags.insert(finalFlags.begin(), "link");
			}

			RemoveDuplicates(finalFlags);
			for (const auto& f : finalFlags)
			{
				command += " " + frontArg + f;
			}

			//link 

			auto needs_link = [&globalData](
				const path& output,
				const vector<path>& objects
				) -> bool
				{
					if (!exists(output)) return true;

					file_time_type exeTime = last_write_time(output);

					if (exeTime < kmakeTime) return true;

					for (const auto& o : objects)
					{
						if (!exists(o)
							|| last_write_time(o) > exeTime)
						{
							return true;
						}
					}

					for (const auto& l : globalData.targetProfile.links)
					{
						if (exists(l)
							&& last_write_time(l) > exeTime)
						{
							return true;
						}
					}

					return false;
				};

			Log::Print("===========================================================================\n", true);

			if (needs_link(outputPath, objFiles))
			{
				Log::Print(
					"Starting to link via '" + command + "'.",
					"LANGUAGE_C_CPP",
					LogType::LOG_INFO,
					0,
					true);

				Log::Print(" ", true);

				if (system(command.c_str()) != 0)
				{
					KalaMakeCore::ForceClose(
						"LANGUAGE_C_CPP",
						"Failed to link '" + outputPath.string() + "'!");
				}

				if (isWindows
					&& globalData.targetProfile.binaryType == BinaryType::SHARED
					&& globalData.targetProfile.compiler == CompilerType::ZIG)
				{
					for (auto& f : directory_iterator(globalData.targetProfile.buildPath))
					{
						path file = path(f);
						if (file.extension() == ".lib")
						{
							string err = RenamePath(file, globalData.targetProfile.binaryName + ".lib");
							if (!err.empty())
							{
								KalaMakeCore::ForceClose(
									"LANGUAGE_C_CPP",
									"Failed to rename Zig-created lib! Reason: " + err);
							}
						}
					}
				}

				Log::Print(
					"Finished linking to output '" + outputPath.string() + "'!",
					"LANGUAGE_C_CPP",
					LogType::LOG_SUCCESS,
					0,
					true);
			}
			else
			{
				Log::Print(
					"Skipping linking of output '" + outputPath.string() + "' because there are no new object files.",
					"LANGUAGE_C_CPP",
					LogType::LOG_INFO,
					0,
					true);
			}
			};

	//
	// COMPILE AND LINK
	//

	vector<path> objFiles = compile();
	
	//add manually added object files to final list
	for (const size_t idx : objIndices)
	{
		objFiles.push_back(globalData.targetProfile.sources[idx]);
	}
	
	if (globalData.targetProfile.binaryType != BinaryType::OBJECT) link(objFiles);
	else
	{
		Log::Print(
			"Skipping linking of output because binary type is 'object'.",
			"LANGUAGE_C_CPP",
			LogType::LOG_INFO,
			0,
			true);
	}

	//
	// POST BUILD ACTIONS
	//

	if (!globalData.targetProfile.postBuildActions.empty())
	{
		Log::Print("\n===========================================================================\n", true);

		Log::Print(
			"Starting to run post build actions.",
			"LANGUAGE_C_CPP",
			LogType::LOG_INFO,
			0,
			true);

		for (const auto& a : globalData.targetProfile.postBuildActions)
		{
			Log::Print("\naction: " + a, true);

			if (system(a.c_str()) != 0)
			{
				KalaMakeCore::ForceClose(
					"LANGUAGE_C_CPP",
					"Failed to run post build action '" + a + "'!");
			}
		}

		Log::Print(" ", true);

		Log::Print(
			"Finished all post build actions!",
			"LANGUAGE_C_CPP",
			LogType::LOG_SUCCESS,
			0,
			true);
	}
}
