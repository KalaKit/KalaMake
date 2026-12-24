//Copyright(C) 2026 Lost Empire Entertainment
//This program comes with ABSOLUTELY NO WARRANTY.
//This is free software, and you are welcome to redistribute it under certain conditions.
//Read LICENSE.md for more information.

#include <string>
#include <vector>
#include <filesystem>

#include "language/kma_language.hpp"
#include "core/kma_core.hpp"
#include "core/kma_generate.hpp"

#include "log_utils.hpp"

using KalaHeaders::KalaCore::ContainsValue;
using KalaHeaders::KalaCore::RemoveDuplicates;

using KalaHeaders::KalaLog::Log;
using KalaHeaders::KalaLog::LogType;

using KalaMake::Core::KalaMakeCore;
using KalaMake::Language::GlobalData;
using KalaMake::Core::BinaryType;
using KalaMake::Core::CompilerLauncherType;
using KalaMake::Core::TargetType;
using KalaMake::Core::BuildType;
using KalaMake::Core::WarningLevel;
using KalaMake::Core::CustomFlag;
using KalaMake::Core::Generate;
using KalaMake::Core::VSCode_Launch;
using KalaMake::Core::VSCode_Task;

using std::string;
using std::string_view;
using std::vector;
using std::filesystem::path;
using std::filesystem::current_path;
using std::filesystem::exists;
using std::filesystem::file_time_type;
using std::filesystem::last_write_time;

// zig + linux-gnu
constexpr string_view target_type_zig_linux_gnu = "x86_64-linux-gnu";
// zig + linux-musl
constexpr string_view target_type_zig_linux_musl = "x86_64-linux-musl";
// zig + windows-msvc
constexpr string_view target_type_zig_windows_msvc = "x86_64-windows-msvc";
// zig + windows-gnu
constexpr string_view target_type_zig_windows_gnu = "x86_64-windows-gnu";

static path mainZig{};
static vector<path> objFiles{};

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
	void LanguageCore::Compile_Zig(GlobalData& globalData)
	{
		PreCheck(globalData);
		Compile_Final(globalData);
	}
}

void PreCheck(GlobalData& globalData)
{
	//
	// ENSURE REQUIRED FIELDS ARE NOT MISSING
	//

	if (globalData.targetProfile.buildType == BuildType::INVALID)
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Field 'buildtype' must be assigned in Zig!");
    }

    //
    // ENSURE UNSUPPORTED FIELDS ARE NOT USED
    //

    if (globalData.targetProfile.compilerLauncher != CompilerLauncherType::INVALID)
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Field 'compilerlauncher' is not supported in Zig!");
    }
    if (!globalData.targetProfile.headers.empty())
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Field 'headers' is not supported in Zig!");
    }
    if (globalData.targetProfile.warningLevel != WarningLevel::TYPE_INVALID)
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Field 'warninglevel' is not supported in Zig!");
    }
    if (!globalData.targetProfile.linkFlags.empty())
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Field 'linkflags' is not supported in Zig!");
    }

    if (!globalData.targetProfile.defines.empty())
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Field 'defines' is not supported in Zig!");
    }
    if (globalData.targetProfile.jobs != 0)
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Field 'jobs' is not supported in Zig!");
    }

	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::EXPORT_COMPILE_COMMANDS))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Custom flag 'export-compile-commands' is not supported in Zig!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::WARNINGS_AS_ERRORS))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Custom flag 'warnings-as-errors' is not supported in Zig!");
	}
    if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::MSVC_STATIC_RUNTIME))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Custom flag 'msvc-static-runtime' is not supported in Zig!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::GENERATE_SYMBOLS))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Custom flag 'generate-symbols' is not supported in Zig!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::NO_CONSOLE))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Custom flag 'no-console' is not supported in Java!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::PACKAGE_JAR))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Custom flag 'package-jar' is not supported in Zig!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::JAVA_WIN_CONSOLE))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Custom flag 'java-win-console' is not supported in Zig!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::EXPORT_JAVA_SLN))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Custom flag 'export-java-sln' is not supported in Zig!");
	}
	if (ContainsValue(
		globalData.targetProfile.customFlags, 
		CustomFlag::PYTHON_ONE_FILE))
	{
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Custom flag 'python-one-file' is not supported in Zig!");
	}
	
    if (globalData.targetProfile.binaryType == BinaryType::OBJECT
        && !globalData.targetProfile.links.empty())
    {
        KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
			"Links are not allowed for object output!");
    }

    //
	// FILTER OUT BAD SOURCE FILES 
	//

	for (const auto& p : globalData.targetProfile.sources)
	{
		if (p.extension() == ".zig"
			&& (p.stem() == "main"
			|| p.stem() == "root"))
		{
			if (!mainZig.empty())
			{
                KalaMakeCore::ForceClose(
				    "LANGUAGE_ZIG",
				    "Cannot have more than one main Zig script! Please ensure you only have one main.zig or root.zig script, and not both.");
			}

            if (is_empty(p))
            {
                KalaMakeCore::ForceClose(
				    "LANGUAGE_ZIG",
				    "Main Zig script was empty!");
            }

            mainZig = p;
		}
		
		if (p.extension() == ".obj"
			|| p.extension() == ".o")
		{
			objFiles.push_back(p);
		}
	}

    if (mainZig.empty()
        && objFiles.empty())
    {
        KalaMakeCore::ForceClose(
            "LANGUAGE_ZIG",
            "Did not find main Zig script or any object files! Please ensure main.zig, root.zig or at least one object file is added to sources.");
    }

	auto should_exclude = [](const path& target) -> bool
		{
			return (target.string().starts_with('!'));
		};

	auto should_remove = [](
		const path& target) -> bool
		{
			if (!exists(target)
				|| is_directory(target)
				|| !is_regular_file(target)
				|| !target.has_extension())
			{
				return true;
			}

			return
				target.extension() != ".zig"
				&& target.extension() != ".o"
				&& target.extension() != ".obj";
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
						"LANGUAGE_ZIG",
						"Cannot ignore target '" + target.string() + "' if it hasn't already been added to sources list!");
				}
			}

			exclusions.push_back(withoutExclamation);

			Log::Print(
				"Ignoring excluded source script path '" + (*itMatch).string() + "'.",
				"LANGUAGE_ZIG",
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
				"LANGUAGE_ZIG",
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
				"LANGUAGE_ZIG",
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
				"LANGUAGE_ZIG",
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
				"LANGUAGE_ZIG",
				"Cannot add object files to object binary!");
		}

		finalSources.push_back(target);
	}

	if (finalSources.empty())
	{
		KalaMakeCore::ForceClose(
			"LANGUAGE_ZIG",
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
	//
	// PRE BUILD ACTIONS
	//

	if (!globalData.targetProfile.preBuildActions.empty())
	{
		Log::Print(
			"Starting to run pre build actions.",
			"LANGUAGE_ZIG",
			LogType::LOG_INFO,
			0,
			true);

		for (const auto& a : globalData.targetProfile.preBuildActions)
		{
			Log::Print("\naction: " + a, true);

			if (system(a.c_str()) != 0)
			{
				KalaMakeCore::ForceClose(
					"LANGUAGE_ZIG",
					"Failed to run pre build action '" + a + "'!");
			}
		}

		Log::Print(" ", true);

		Log::Print(
			"Finished all pre build actions!",
			"LANGUAGE_ZIG",
			LogType::LOG_SUCCESS,
			0,
			true);

		Log::Print("\n===========================================================================\n", true);
	}

	//
	// GENERATE STEPS
	//

	GenerateSteps(globalData);

	//
	// COMPILE
	//

    auto compile = [&globalData]() -> void
        {
            string command{};

            //set compiler

            command = "zig";

            //set binary type

            switch(globalData.targetProfile.binaryType)
            {
            case BinaryType::EXECUTABLE:
            {
                command += " build-exe";

#if defined(KLIN_ANY)
                //add missing libc flag on linux
                command += " -lc";
#endif

                break;
            }
            case BinaryType::OBJECT:
            {
                command += " build-obj";
                
                break;
            }
            case BinaryType::SHARED:
            {
                command += " build-lib -dynamic";

#if defined(KLIN_ANY)
                //use the correct soname for linux
                command += " --name " + globalData.targetProfile.binaryName;

                //add missing libc flag on linux
                command += " -lc";
#endif

                break;
            }
            case BinaryType::STATIC:
            {
                command += " build-lib";
                break;
            }
            default: break;
            }

            //set flags

            vector<string> finalFlags = globalData.targetProfile.compileFlags;

            switch (globalData.targetProfile.buildType)
            {
            case BuildType::DEBUG:
            {
                finalFlags.push_back("-O Debug");
                break;
            }
            case BuildType::RELEASE:
            {
                finalFlags.push_back("-O ReleaseFast");
                if (globalData.targetProfile.binaryType != BinaryType::OBJECT)
                {
                    finalFlags.push_back("-fstrip");
                }
				break;
            }
            case BuildType::MINSIZEREL:
            {
                finalFlags.push_back("-O ReleaseSmall");
                if (globalData.targetProfile.binaryType != BinaryType::OBJECT)
                {
                    finalFlags.push_back("-fstrip");
                }
				break;
            }
            case BuildType::RELDEBUG:
            {
                finalFlags.push_back("-O ReleaseSafe");
                break;
            }
            default: break;
            }

            RemoveDuplicates(finalFlags);

			for (const auto& f : finalFlags)
			{
				command += " " + f;
			}

            //set target type

            switch(globalData.targetProfile.targetType)
            {
            case TargetType::LINUX_GNU:
            {
                command += " -target " + string(target_type_zig_linux_gnu);
                break;
            }
            case TargetType::LINUX_MUSL:
            {
                command += " -target " + string(target_type_zig_linux_musl);
                break;
            }
            case TargetType::WINDOWS_MSVC:
            {
                command += " -target " + string(target_type_zig_windows_msvc);
                break;
            }
            case TargetType::WINDOWS_GNU:
            {
                command += " -target " + string(target_type_zig_windows_gnu);
                break;
            }
            default: break;
            }

            //set main source

            if (!mainZig.empty()) command += " \"" + mainZig.string() + "\"";
            
            //set object files
            
            for (const path& p : objFiles)
            {
                command += " \"" + p.string() + "\"";
            }

            //set links

            for (const auto& l : globalData.targetProfile.links)
            {
				if (!path(l).has_extension())
				{
					command += " -l" + l.string();
				}
				else
				{
					path lpath = l;
					path lpathDir = lpath.parent_path();
					string lpathName = lpath.stem().string();

                    if (lpathName.starts_with("lib")) lpathName = lpathName.substr(3);

					command += " -L\"" + lpathDir.string() + "\" -l" + lpathName;
				}
            }

            //set output data

            path buildPath = globalData.targetProfile.buildPath;
			string binaryName = globalData.targetProfile.binaryName;

			bool isOnLinux{};
#if defined(KLIN_ANY)
			isOnLinux = true;
#endif

            string extension{};
			if (globalData.targetProfile.binaryType == BinaryType::EXECUTABLE)
			{
				if (isOnLinux) command += " -rpath \\$ORIGIN";

				if ((isOnLinux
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
                if ((isOnLinux
                    && globalData.targetProfile.targetType == TargetType::INVALID)
                    || globalData.targetProfile.targetType == TargetType::LINUX_GNU
                    || globalData.targetProfile.targetType == TargetType::LINUX_MUSL)
                {
                    
                    if (!binaryName.ends_with(".o")) extension = ".o";
                }
                else if ((!isOnLinux
                    && globalData.targetProfile.targetType == TargetType::INVALID)
                    || globalData.targetProfile.targetType == TargetType::WINDOWS_MSVC
                    || globalData.targetProfile.targetType == TargetType::WINDOWS_GNU)
                {
                    if (!binaryName.ends_with(".obj")) extension = ".obj";
                }
			}
			else if (globalData.targetProfile.binaryType == BinaryType::SHARED)
			{
				if ((isOnLinux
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
				if ((isOnLinux
					&& globalData.targetProfile.targetType == TargetType::INVALID)
					|| globalData.targetProfile.targetType == TargetType::LINUX_GNU
					|| globalData.targetProfile.targetType == TargetType::LINUX_MUSL
					|| globalData.targetProfile.targetType == TargetType::WINDOWS_GNU)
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

            //set output path

            command += " -femit-bin=\"" + outputPath.string() + "\"";

#if defined(KWIN_ANY)
			if (globalData.targetProfile.binaryType == BinaryType::SHARED)
			{
				path libOutputPath = path(buildPath / string(binaryName + ".lib"));
				command += " -femit-implib=\"" + libOutputPath.string() + "\"";
			}
#endif

            //compile

            bool isAnyNewer{};

            file_time_type kmakeTime = last_write_time(globalData.projectFile);

            if (exists(outputPath))
            {
                file_time_type outputWriteTime = last_write_time(outputPath);

				if (kmakeTime > outputWriteTime) isAnyNewer = true;

				if (!isAnyNewer)
				{
					for (const auto& s : globalData.targetProfile.sources)
					{
						if (outputWriteTime < last_write_time(s))
						{
							isAnyNewer = true;
							break;
						}
					}
				}

                if (!isAnyNewer)
                {
                    for (const auto& l : globalData.targetProfile.links)
                    {
                        if (exists(l)
                            && outputWriteTime < last_write_time(l))
                        {
                            isAnyNewer = true;
                            break;
                        }
                    }
                }
            }

            if (isAnyNewer
                || !exists(outputPath))
            {
				Log::Print(
					"Starting to compile via '" + command + "'.",
					"LANGUAGE_ZIG",
					LogType::LOG_INFO,
					0,
					true);

                Log::Print(" ", true);

                if (system(command.c_str()) != 0)
                {
					KalaMakeCore::ForceClose(
						"LANGUAGE_ZIG",
						"Failed to compile '" + outputPath.string() + "'!");
                }

				Log::Print(
					"Finished compiling to output '" + outputPath.string() + "'!",
					"LANGUAGE_ZIG",
					LogType::LOG_SUCCESS,
					0,
					true);
            }
            else
            {
				Log::Print(
					"Skipping compiling to output '" + outputPath.string() + "' because there are no new source files.",
					"LANGUAGE_ZIG",
					LogType::LOG_INFO,
					0,
					true);
            }
        };

    compile();

    //
	// POST BUILD ACTIONS
	//

	if (!globalData.targetProfile.postBuildActions.empty())
	{
		Log::Print("\n===========================================================================\n", true);

		Log::Print(
			"Starting to run post build actions.",
			"LANGUAGE_ZIG",
			LogType::LOG_INFO,
			0,
			true);

		for (const auto& a : globalData.targetProfile.postBuildActions)
		{
			Log::Print("\naction: " + a, true);

			if (system(a.c_str()) != 0)
			{
				KalaMakeCore::ForceClose(
					"LANGUAGE_ZIG",
					"Failed to run post build action '" + a + "'!");
			}
		}

		Log::Print(" ", true);

		Log::Print(
			"Finished all post build actions!",
			"LANGUAGE_ZIG",
			LogType::LOG_SUCCESS,
			0,
			true);
	}
}
