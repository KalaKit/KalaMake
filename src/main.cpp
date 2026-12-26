//Copyright(C) 2026 Lost Empire Entertainment
//This program comes with ABSOLUTELY NO WARRANTY.
//This is free software, and you are welcome to redistribute it under certain conditions.
//Read LICENSE.md for more information.

#include <chrono>
#include <thread>
#include <fstream>
#include <filesystem>
#include <iomanip>

#include "kc_core.hpp"

#include "core/kma_core.hpp"

#include "count/kma_count.hpp"

using KalaCLI::KalaCLICore;
using KalaCLI::COMMAND_PREFIX;

using KalaMake::Core::KalaMakeCore;
using KalaMake::Core::StartType;
using KalaMake::Count::CountCore;

using std::string;
using std::string_view;
using std::vector;
using std::chrono::milliseconds;
using std::this_thread::sleep_for;
using std::ifstream;
using std::filesystem::exists;
using std::filesystem::directory_entry;
using std::filesystem::recursive_directory_iterator;
using std::filesystem::directory_options;


static constexpr string_view KALAMAKE_VERSION = "2.1.0";

static void Command_Version(const vector<string>& _)
{
    KalaCLICore::AppendToPage("KalaMake " + string(KALAMAKE_VERSION));
}
static void Command_Validate(const vector<string>& params)
{
    if (params.size() < 2)
    {
        KalaCLICore::AppendToPage("ERROR: Not enough arguments! You must pass a .kmake path and target profile.");

        return;
    }
    else if (params.size() > 2)
    {
        KalaCLICore::AppendToPage("ERROR: Too many arguments! You can only pass a .kmake path and target profile.");

        return;
    }
    
    KalaMakeCore::OpenFile(StartType::VALIDATE, params);
}
static void Command_Compile(const vector<string>& params)
{
    if (params.size() < 2)
    {
        KalaCLICore::AppendToPage("ERROR: Not enough arguments! You must pass a .kmake path and target profile.");

        return;
    }
    else if (params.size() > 2)
    {
        KalaCLICore::AppendToPage("ERROR: Too many arguments! You can only pass a .kmake path and target profile.");

        return;
    }
    
    KalaMakeCore::OpenFile(StartType::COMPILE, params);
}

static void Command_Count(const vector<string>& params)
{
    if (params.size() < 1)
    {
        KalaCLICore::AppendToPage("ERROR: Not enough arguments! You must pass a path to a file/folder.");

        return;
    }

    vector<CountCore::FileCount> counts;
    int totalFileCount = 0;
    int totalBlankCount = 0;
    int totalCommentCount = 0;
    int totalLineCount = 0;
    int totalCodeCount = 0;

    int initialPadding = 20;
    int padding = 10;

    for (const string& ref : params)
    {
        if (!ref.starts_with('"') || !ref.ends_with('"'))
        {
             KalaCLICore::AppendToPage("ERROR: Paths must be encapsulated with a \"");

             return;
        }

        string sanitizedPath = ref.substr(1, ref.size() -2);
        if (!exists(sanitizedPath))
        {
            KalaCLICore::AppendToPage("ERROR: Path does not exist: " + sanitizedPath);

            return;
        }

        if (std::filesystem::is_regular_file(sanitizedPath))
        {
            CountCore::CountFile(sanitizedPath, counts);
        }
        else if (std::filesystem::is_directory(sanitizedPath))
        {
            for (const directory_entry& dir_entry : recursive_directory_iterator(sanitizedPath, directory_options::skip_permission_denied))
            {
                if (dir_entry.is_regular_file())
                {
                    CountCore::CountFile(dir_entry.path(), counts);
                }
            }
        }
    }

    string decoration;

    for (int i = 0; i < 75; i++)
    {
        decoration += "=";
    }
    KalaCLICore::AppendToPage(decoration);

    // Headings
    std::stringstream headers;
    headers << std::left << std::setw(initialPadding) << "Language"
        << std::setw(padding) << "Files"
        << std::setw(padding) << "Lines"
        << std::setw(padding) << "Blanks"
        << std::setw(padding) << "Comments"
        << std::setw(padding) << "Code";

    KalaCLICore::AppendToPage(headers.str());

    // Languages
    std::stringstream languages;
    for (auto i : counts)
    {
        languages.str("");
        languages.clear();

        languages << std::left << std::setw(initialPadding) << i.language << std::setw(padding)
        << i.files << std::setw(padding) << i.lines << std::setw(padding) << i.blanks << std::setw(padding) << i.comments << std::setw(padding) << i.code;

        totalFileCount      += i.files;
        totalLineCount      += i.lines;
        totalBlankCount     += i.blanks;
        totalCommentCount   += i.comments;
        totalCodeCount      += i.code;

        KalaCLICore::AppendToPage(languages.str());
    }

    KalaCLICore::AppendToPage(decoration);

    std::stringstream total;
    total << std::left
      << std::setw(initialPadding) << "Total"
      << std::setw(padding) << totalFileCount
      << std::setw(padding) << totalLineCount
      << std::setw(padding) << totalBlankCount
      << std::setw(padding) << totalCommentCount
      << std::setw(padding) << totalCodeCount;
    KalaCLICore::AppendToPage(total.str());
    KalaCLICore::AppendToPage(decoration);
}

int main(int argc, char* argv[])
{
    //all commands require -- prefix
    KalaCLICore::SetPrefixlessInputAction([](string& _)
        {
            KalaCLICore::AppendToPage("ERROR: You must add the '" + string(COMMAND_PREFIX) + "' prefix to commands!");
        });

    KalaCLICore::AddCommand(
        {
            .allowInHeadlessMode = true,
            .primaryParam = "version",
            .description =
                "Prints current KalaMake version.",
            .targetFunction = [](const vector<string>& params) { Command_Version(params); }
        });

    KalaCLICore::AddCommand(
        {
            .allowInHeadlessMode = true,
            .primaryParam = "validate",
            .description =
                "Validates a kalamake file, "
				"second parameter must be valid path to a .kmake file, "
				"third parameter must be a valid profile in the .kmake file.",
            .targetFunction = [](const vector<string>& params) { Command_Validate(params); }
        });

    KalaCLICore::AddCommand(
        {
            .allowInHeadlessMode = true,
            .primaryParam = "compile",
            .description =
                "Compile a project from a kalamake file, "
				"second parameter must be valid path to a .kmake file, "
				"third parameter must be a valid profile in the .kmake file.",
            .targetFunction = [](const vector<string>& params) { Command_Compile(params); }
        });

    KalaCLICore::AddCommand(
        {
            .allowInHeadlessMode = true,
            .primaryParam = "count",
            .description =
                "Counts lines of code in a given path, "
				"all other parameters must be a valid path to a file or folder.",
            .targetFunction = [](const vector<string>& params) { Command_Count(params); }
        });

    if (argc > 1)
    {
        string command{};
        for (int i = 1; i < argc; ++i)
        {
            if (i > 1) command += " ";
            command += argv[i];
        }

        KalaMakeCore::SetHeadlessModeState(true);
        KalaCLICore::SendCommand(command);

        //always exits if a command was passed, otherwise goes into cli mode
        exit(0);
    }

    KalaCLICore::SetConsoleWritesToPageState(true);
    KalaCLICore::SetWrapState(true);
    KalaCLICore::SetPageTitle("KalaMake " + string(KALAMAKE_VERSION));

    KalaCLICore::AppendToPage(" ");
    KalaCLICore::AppendToPage("Type '" + string(COMMAND_PREFIX) + "help' to list all commands.");
    
    while(true)
    {
        KalaCLICore::UpdateDisplayedContent();

        sleep_for(milliseconds(33)); //30 frames per second
    }

    return 0;
}
