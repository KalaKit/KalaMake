//Copyright(C) 2026 Lost Empire Entertainment
//This program comes with ABSOLUTELY NO WARRANTY.
//This is free software, and you are welcome to redistribute it under certain conditions.
//Read LICENSE.md for more information.

#include <filesystem>
#include <mutex>
#include <thread>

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

using KalaHeaders::KalaFile::CreateNewDirectory;

using KalaHeaders::KalaString::RemoveFromString;

using KalaHeaders::KalaLog::Log;
using KalaHeaders::KalaLog::LogType;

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

#if defined(KWIN_ANY)
static bool isWindows = true;
#else
static bool isWindows = false;
#endif

constexpr string_view objFolderName = "obj";

//nasm + linux-gnu/linux-musl
constexpr string_view target_type_nasm_linux = "elf64";
//nasm + windows-msvc/windows-gnu
constexpr string_view target_type_nasm_windows = "win64";

//gcc + linux-gnu
constexpr string_view target_type_linux_gnu_gcc = "x86_64-linux-gnu-gcc";
//clang + linux-gnu
constexpr string_view target_type_linux_gnu_clang = "x86_64-linux-gnu";

//gcc + linux-musl
constexpr string_view target_type_linux_musl_gcc = "x86_64-linux-musl-gcc";
//clang + linux_musl
constexpr string_view target_type_linux_musl_clang = "x86_64-linux-musl";

//gcc + windows-gnu
constexpr string_view target_type_win_gnu_gcc = "x86_64-w64-mingw32-gcc";
//clang + windows-gnu
constexpr string_view target_type_win_gnu_clang = "x86_64-windows-gnu";

//clang + windows-msvc
constexpr string_view target_type_win_msvc_clang = "x86_64-pc-windows-msvc";

static file_time_type kmakeTime{};

static string linker{};

static void PreCheck(GlobalData& globalData);

static void Compile_Final(const GlobalData& globalData);

static void GenerateSteps(const GlobalData& globalData)
{
	bool canGenerateVSCodeSln = ContainsValue(globalData.targetProfile.customFlags, CustomFlag::EXPORT_VSCODE_SLN);

	if (canGenerateVSCodeSln)
	{
		path relativeBuildPath = relative(globalData.targetProfile.buildPath, current_path());
		path programPath = relativeBuildPath / globalData.targetProfile.binaryName;

		VSCode_Launch launch
		{
			.name = globalData.targetProfile.profileName,
			.type = "lldb",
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

	if (canGenerateVSCodeSln)
	{
		Log::Print("===========================================================================\n", true);
	}
}

namespace KalaMake::Language
{
	void LanguageCore::Compile_Assembly(GlobalData& globalData)
	{
		PreCheck(globalData);
		Compile_Final(globalData);
	}
}

void PreCheck(GlobalData& globalData)
{
	if (globalData.targetProfile.standard == StandardType::INVALID)
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Field 'standard' must be assigned!");
	}
	if (globalData.targetProfile.buildType == BuildType::INVALID)
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Field 'buildtype' must be assigned!");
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
	
	if (globalData.targetProfile.compilerLauncher != CompilerLauncherType::INVALID)
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Field 'compilerlauncher' is not supported!");
	}
	if (!globalData.targetProfile.headers.empty())
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Field 'headers' is not supported!");
	}

	if (ContainsValue(
			globalData.targetProfile.customFlags, 
			CustomFlag::EXPORT_COMPILE_COMMANDS))
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Custom flag 'export-compile-commands' is not supported!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::MSVC_STATIC_RUNTIME))
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Custom flag 'msvc-static-runtime' is not supported!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::GENERATE_SYMBOLS))
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Custom flag 'generate-symbols' is not supported!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::NO_CONSOLE))
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Custom flag 'no-console' is not supported!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::PACKAGE_JAR))
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Custom flag 'package-jar' is not supported!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::JAVA_WIN_CONSOLE))
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Custom flag 'java-win-console' is not supported!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::EXPORT_JAVA_SLN))
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Custom flag 'export-java-sln' is not supported!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::PYTHON_ONE_FILE))
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Custom flag 'python-one-file' is not supported!");
	}
	
	if (globalData.targetProfile.binaryType == BinaryType::STATIC)
	{
		if (!globalData.targetProfile.linkFlags.empty())
		{
			KalaMakeCore::ForceClose(
				"LANGUAGE_ASSEMBLY",
				"Link flags are not supported for static libraries!");
		}
	}
	
	if (globalData.targetProfile.binaryType == BinaryType::OBJECT
		&& !globalData.targetProfile.links.empty())
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"Links are not allowed for object output!");
	}
	
	if (globalData.targetProfile.binaryType == BinaryType::STATIC)
	{
#if defined(KWIN_ANY)
		if (globalData.targetProfile.targetType != TargetType::WINDOWS_MSVC)
		{
			linker = "ar rcs";
		}
		else linker = "lib";
#else
		linker = "ar rcs";
#endif
	}
	else
	{
		if (system("clang --version") == 0) linker = "clang";
#if !defined(KWIN_MSVC)
		if (linker.empty()
			&& system("gcc --version") == 0) linker = "gcc";
#else
		if (linker.empty()
			&& system("cl /?") == 0)
		{
			linker = "cl";
		}
#endif
		
		if (linker.empty())
		{
			KalaMakeCore::ForceClose(
				"LANGUAGE_ASSEMBLY",
				"No valid linker was found!");
		}
	}

	//
	// FILTER OUT BAD SOURCE FILES 
	//
	
	auto should_remove = [](const path& target) -> bool
		{
			if (!exists(target)
				|| is_directory(target)
				|| !is_regular_file(target)
				|| !target.has_extension())
			{
				return true;
			}

			string ext = target.extension().string();
			
			if (ext != ".asm"
				&& ext != ".o"
				&& ext != ".obj")
			{
				return true;
			}
			
			return false;
		};

	bool foundInvalid{};
	vector<path>& sources = globalData.targetProfile.sources;
	vector<path> finalSources{};

	for (const auto& target : sources)
	{
		if (should_remove(target))
		{
			Log::Print(
				"Ignoring invalid source script path '" + target.string() + "'",
				"LANGUAGE_ASSEMBLY",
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
				"LANGUAGE_ASSEMBLY",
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
				"LANGUAGE_ASSEMBLY",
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
				"LANGUAGE_ASSEMBLY",
				"Cannot add object files to object binary!");
		}

		finalSources.push_back(target);
	}

	if (finalSources.empty())
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ASSEMBLY",
			"No sources were remaining after cleaning source scripts list!");
	}

	if (foundInvalid)
	{
		globalData.targetProfile.sources = std::move(finalSources);

		Log::Print("\n===========================================================================\n", true);
	}
}

void Compile_Final(const GlobalData& globalData)
{
	const string frontArg = globalData.targetProfile.compiler == CompilerType::NASM
		? "-"
		: "/";
		
	//
	// PRE BUILD ACTIONS
	//
	
	if (!globalData.targetProfile.preBuildActions.empty())
	{
		Log::Print(
			"Starting to run pre build actions.",
			"LANGUAGE_ASSEMBLY",
			LogType::LOG_INFO,
			0,
			true);
			
		for (const auto& a : globalData.targetProfile.preBuildActions)
		{
			Log::Print("\naction: " + a);
			
			if (system(a.c_str()) != 0)
			{
				KalaMakeCore::ForceClose(
					"LANGUAGE_ASSEMBLY",
					"Failed to run pre build action '" + a + "'!");
			}
		}

		Log::Print(" ", true);

		Log::Print(
			"Finished all pre build actions!",
			"LANGUAGE_ASSEMBLY",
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
		&frontArg,
		&globalData,
		&objIndices]() -> vector<path>
		{
			const bool isMasm = globalData.targetProfile.compiler == CompilerType::MASM;
			
			string command{};
			
			//set compiler
			
			command += isMasm
				? "ml64"
				: "nasm";
			string targetTriple{};
			
			switch (globalData.targetProfile.targetType)
			{
			case TargetType::WINDOWS_MSVC:
			case TargetType::WINDOWS_GNU:
				if (!isMasm) targetTriple = " -f " + string(target_type_nasm_windows);
				break;
			case TargetType::LINUX_GNU:
			case TargetType::LINUX_MUSL:
				targetTriple = " -f " + string(target_type_nasm_linux);
				break;
			default:
				break;
			}
			
			command += targetTriple;
			
			//set compile flags and warning level
			
			vector<string> finalFlags = globalData.targetProfile.compileFlags;
			
			if (ContainsValue(
				globalData.targetProfile.customFlags, 
				CustomFlag::WARNINGS_AS_ERRORS))
			{
				if (isMasm) finalFlags.push_back("WX");
				else        finalFlags.push_back("Werror");
			}
			
			bool generateSymbols = ContainsValue(
				globalData.targetProfile.customFlags,
				CustomFlag::GENERATE_SYMBOLS)
				|| globalData.targetProfile.binaryType == BinaryType::OBJECT;
				
			//always use multipass instruction encoding optimization for NASM
			if (!isMasm) finalFlags.push_back("Ox");
				
			switch (globalData.targetProfile.buildType)
			{
			case BuildType::DEBUG:
			case BuildType::RELDEBUG:
			{
				if (isMasm) finalFlags.push_back("Zi"); //generate full debugging info
				else
				{
					finalFlags.push_back("g"); //generate debugging info
					
					if (globalData.targetProfile.targetType == TargetType::WINDOWS_MSVC
						|| globalData.targetProfile.targetType == TargetType::WINDOWS_GNU)
					{
						finalFlags.push_back("F cv8"); //generate CodeView debug data
					}
					else finalFlags.push_back("F dwarf"); //generate DWARF debug data
				}
				break;
			}
			case BuildType::RELEASE:
			case BuildType::MINSIZEREL:
			{
				if (generateSymbols)
				{
					if (isMasm) finalFlags.push_back("Zi"); //generate full debugging info
					else
					{
						finalFlags.push_back("g"); //generate debugging info
						
						if (globalData.targetProfile.targetType == TargetType::WINDOWS_MSVC
							|| globalData.targetProfile.targetType == TargetType::WINDOWS_GNU)
						{
							finalFlags.push_back("F cv8"); //generate CodeView debug data
						}
						else finalFlags.push_back("F dwarf"); //generate DWARF debug data
					}
				}
				break;
			}
			
			default: break;
			}

			switch (globalData.targetProfile.warningLevel)
			{
			case WarningLevel::TYPE_BASIC:
			{
				if (isMasm) finalFlags.push_back("W1");
				else
				{
					finalFlags.push_back("Wlabel");
					finalFlags.push_back("Wnumber");
				}
				break;
			}
			case WarningLevel::TYPE_NORMAL:
			{
				if (isMasm) finalFlags.push_back("W2");
				else
				{
					finalFlags.push_back("Wlabel");
					finalFlags.push_back("Wnumber");
					finalFlags.push_back("Wea");
				}
				break;
			}
			case WarningLevel::TYPE_STRONG:
			{
				if (isMasm) finalFlags.push_back("W3");
				else
				{
					finalFlags.push_back("Wlabel");
					finalFlags.push_back("Wnumber");
					finalFlags.push_back("Wea");
					finalFlags.push_back("Wfloat");
				}
				break;
			}
			case WarningLevel::TYPE_STRICT:
			{
				if (isMasm) finalFlags.push_back("W3");
				else
				{
					finalFlags.push_back("Wlabel");
					finalFlags.push_back("Wnumber");
					finalFlags.push_back("Wea");
					finalFlags.push_back("Wfloat");
					finalFlags.push_back("Wobsolete");
					finalFlags.push_back("Wpp");
				}
				break;
			}
			case WarningLevel::TYPE_ALL:
			{
				if (isMasm) finalFlags.push_back("W3");
				else        finalFlags.push_back("Wall");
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
						"LANGUAGE_ASSEMBLY",
						"Failed to create new obj dir for compilation! Reason: " + errorMsg);
				}
			}
			
			string binaryName = globalData.targetProfile.binaryName;
			
			string extension = isWindows ? ".obj" : ".o";
			
			string objFront = isMasm
				? "/Fo:"
				: "-o";
				
			vector<path> compiledObj{};
			mutex m_compiledObj{};
			
			kmakeTime = last_write_time(globalData.projectFile);
			
			auto needs_compile = [](
				const path& source,
				const path& object) -> bool
				{
					if (!exists(object)) return true;
					
					const file_time_type objTime = last_write_time(object);
					const file_time_type srcTime = last_write_time(source);
					
					return objTime < kmakeTime || objTime < srcTime;
				};
				
			auto compile = [
				&globalData,
				&buildPath,
				&extension,
				&command,
				&objFront,
				needs_compile,
				&compiledObj,
				&m_compiledObj](int targetIndex) -> void
				{
					const path& s = globalData.targetProfile.sources[targetIndex];
					
					path objPath = buildPath / (s.stem().string() + extension);
					
					string perFileCommand = command;
					
					perFileCommand += " \"" + s.string() + "\"";
					perFileCommand += " " + objFront + " \"" + objPath.string() + "\"";
					
					if (needs_compile(s, objPath))
					{
						Log::Print(
							"Starting to compile via '" + perFileCommand + "'",
							"LANGUAGE_ASSEMBLY",
							LogType::LOG_INFO,
							0,
							true);
							
						if (system(perFileCommand.c_str()) != 0)
						{
							KalaMakeCore::ForceClose(
								"LANGUAGE_ASSEMBLY",
								"Failed to compile object file '" + objPath.string() + "'!");
						}
					}
					else
					{
						Log::Print(
							"Skipping compilation of object file '" + perFileCommand + "' because it is newer than its source.\n",
							"LANGUAGE_ASSEMBLY",
							LogType::LOG_INFO,
							0,
							true);
					}
					
					m_compiledObj.lock();
					compiledObj.push_back(objPath);
					m_compiledObj.unlock();
				};
				
			GenerateSteps(globalData);
			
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
							while(true)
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
	
	auto link = [
		&globalData,
		&frontArg](const vector<path>& objFiles) -> void
		{
			const bool isMasm = globalData.targetProfile.compiler == CompilerType::MASM;
			
			string command{};
			
			//set compiler
			
			string compiler = linker;
			string targetTriple{};
			
			if (globalData.targetProfile.binaryType == BinaryType::EXECUTABLE
				|| globalData.targetProfile.binaryType == BinaryType::SHARED)
			{
				if (globalData.targetProfile.targetType == TargetType::LINUX_GNU)
				{
					if (linker == "gcc") compiler = target_type_linux_gnu_gcc;
					else targetTriple = target_type_linux_gnu_clang;
				}
				else if (globalData.targetProfile.targetType == TargetType::LINUX_MUSL)
				{
					if (linker == "gcc") compiler = target_type_linux_musl_gcc;
					else targetTriple = target_type_linux_musl_clang;
				}
				else if (globalData.targetProfile.targetType == TargetType::WINDOWS_GNU)
				{
					if (linker == "gcc") compiler = target_type_win_gnu_gcc;
					else targetTriple = target_type_win_gnu_clang;
				}
				else
				{
					if (linker == "clang") targetTriple = target_type_win_msvc_clang;
				}
			}
			
			command += compiler;
			
			if (!isWindows
				&& globalData.targetProfile.targetType == TargetType::WINDOWS_GNU
				&& linker == "clang"
				&& (globalData.targetProfile.binaryType == BinaryType::EXECUTABLE
				|| globalData.targetProfile.binaryType == BinaryType::SHARED))
			{
				command += " -fuse-ld=lld";
			}
			
			//-target only for clang
			if (!targetTriple.empty()) command += " -target " + targetTriple;
			
			//set output

			string outputArgFront{};
			string outputArg{};
			
			if (globalData.targetProfile.binaryType == BinaryType::EXECUTABLE
				|| globalData.targetProfile.binaryType == BinaryType::SHARED)
			{
				//link-time shared flag for output
				outputArgFront = globalData.targetProfile.binaryType == BinaryType::SHARED
					? (linker == "cl" ? "/LD" : "-shared")
					: string{};
					
				outputArg = linker == "cl"
					? "/Fe:"
					: "-o ";
			}
			else
			{
				if (compiler == "lib") outputArg = "/OUT";
			}
			
			path buildPath = globalData.targetProfile.buildPath;
			string binaryName = globalData.targetProfile.binaryName;
			
			string extension{};
			if (globalData.targetProfile.binaryType == BinaryType::EXECUTABLE)
			{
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
			
			command += " \"" + outputPath.string() + "\"";
			
			//assemble only, no linking yet
			if (isMasm) command += " /c";
			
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
					
				}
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
			"LANGUAGE_ASSEMBLY",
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
			"LANGUAGE_ASSEMBLY",
			LogType::LOG_INFO,
			0,
			true);

		for (const auto& a : globalData.targetProfile.postBuildActions)
		{
			Log::Print("\naction: " + a, true);

			if (system(a.c_str()) != 0)
			{
				KalaMakeCore::ForceClose(
					"LANGUAGE_ASSEMBLY",
					"Failed to run post build action '" + a + "'!");
			}
		}

		Log::Print(" ", true);

		Log::Print(
			"Finished all post build actions!",
			"LANGUAGE_ASSEMBLY",
			LogType::LOG_SUCCESS,
			0,
			true);
	}
}