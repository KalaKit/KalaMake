#pragma once

#include <string_view>
#include <filesystem>
#include <unordered_map>
#include <fstream>
#include <string>

#include "kc_core.hpp"

using KalaCLI::KalaCLICore;

namespace KalaMake::Count
{
    class CountCore
    {
        public:

        struct FileCount
        {
            std::string_view language;
            int files = 0;
            int lines = 0;
            int blanks = 0;
            int comments = 0;
            int code = 0;
        };

        struct LanguageInfo
        {
            std::string_view name;
            std::string_view single;
            std::string_view multiOpen;
            std::string_view multiClosed;
        };

        static constexpr LanguageInfo CStyle(std::string_view name) {return {name, "//", "/*", "*/"}; }
        static constexpr LanguageInfo HashStyle(std::string_view name) {return {name, "#", "", ""}; }
        static constexpr LanguageInfo XmlStyle(std::string_view name) {return {name, "", "<!--", "-->"}; }
        static constexpr LanguageInfo NoComment(std::string_view name) {return {name, "", "", ""}; }

        static inline LanguageInfo GetLanguage(const std::filesystem::path& filepath)
		{
			static const std::unordered_map<std::string_view, LanguageInfo> extensions =
			{
                {".c", CStyle("C")}, {".h", CStyle("C/C++ Header")},
                {".cpp", CStyle("C++")}, {".cc", CStyle("C++")}, {".cxx", CStyle("C++")}, {".inl", CStyle("C++")},
                {".hpp", CStyle("C++ Header")}, {".hh", CStyle("C++ Header")}, {".hxx", CStyle("C++ Header")},
                {".cs", CStyle("C#")}, {".csx", CStyle("C#")},
                {".rs", CStyle("Rust")},
                {".go", CStyle("Go")},
                {".zig", {"Zig", "//", "", ""}},
                {".odin", CStyle("Odin")},
                {".nim", {"Nim", "#", "#[", "]#"}},
                {".java", CStyle("Java")},

                {".py", HashStyle("Python")}, {".pyw", HashStyle("Python")}, {".pyi", HashStyle("Python")},
                {".lua", {"Lua", "--", "--[[", "]]"}},

                {".sh", HashStyle("Shell")}, {".bash", HashStyle("Bash")}, {".zsh", HashStyle("Zsh")}, {".fish", HashStyle("Fish")},
                {".ps1", {"PowerShell", "#", "<#", "#>"}}, {".psm1", {"PowerShell", "#", "<#", "#>"}},
                {".bat", {"Batch", "REM", "", ""}}, {".cmd", {"Batch", "REM", "", ""}},
                {".kmake", HashStyle("KalaMake")},
                {".cmake", HashStyle("CMake")},
                {".mk", HashStyle("Makefile")},

                {".vert", CStyle("Vertex Shader")}, {".vertex", CStyle("Vertex Shader")}, {".vs", CStyle("Vertex Shader")},
                {".frag", CStyle("Fragment Shader")}, {".fragment", CStyle("Fragment Shader")}, {".fs", CStyle("Fragment Shader")}, {".ps", CStyle("Fragment Shader")},
                {".comp", CStyle("Compute Shader")}, {".compute", CStyle("Compute Shader")},
                {".geom", CStyle("Geometry Shader")}, {".gs", CStyle("Geometry Shader")},
                {".tesc", CStyle("Tessellation Shader")}, {".tese", CStyle("Tessellation Shader")},
                {".shader", CStyle("Shader")}, {".wgsl", CStyle("WGSL")}, {".metal", CStyle("Metal")},

                {".json", NoComment("JSON")}, {".jsonc", CStyle("JSON with Comments")},
                {".yaml", HashStyle("YAML")}, {".yml", HashStyle("YAML")},
                {".toml", HashStyle("TOML")},
                {".xml", XmlStyle("XML")}, {".svg", XmlStyle("SVG")},
                {".ini", {"INI", ";", "", ""}}, {".cfg", HashStyle("Config")}, {".conf", HashStyle("Config")}, {".env", HashStyle("Dotenv")},
                {".gitignore", HashStyle("Git Ignore")},
                {".gitattributes", HashStyle("Git Attributes")},

                {".sql", {"SQL", "--", "/*", "*/"}},
                {".graphql", HashStyle("GraphQL")}, {".gql", HashStyle("GraphQL")},
                {".csv", NoComment("CSV")}, {".tsv", NoComment("TSV")},

                {".txt", NoComment("Text")},
                {".md", XmlStyle("Markdown")}, {".markdown", XmlStyle("Markdown")},
                {".rst", NoComment("reStructuredText")},
                {".tex", {"LaTeX", "%", "", ""}}
            };

            std::string filename = filepath.filename().string();
            if (filename == "Makefile" || filename == "makefile") return HashStyle("Makefile");
            if (filename == "CMakeLists.txt") return HashStyle("CMake");
            if (filename == ".gitignore") return HashStyle("Git Ignore");
            if (filename == ".gitattributes") return HashStyle("Git Attributes");

            std::string extension = filepath.extension().string();
            for (char& c : extension)
            {
                c = std::tolower(static_cast<unsigned char>(c));
            }

            auto it = extensions.find(extension);
            if (it != extensions.end())
            {
                return it->second;
            }

            return NoComment("Unknown");
		}

       static void AddFile(std::vector<FileCount>& counts, std::string_view lang, int lineCount, int blankCount, int commentCount, int codeCount )
        {
            for (auto & i : counts)
            {
                if (i.language == lang)
                {
                    i.files += 1;
                    i.lines += lineCount;
                    i.blanks += blankCount;
                    i.comments += commentCount;
                    i.code += codeCount;
                    return;
                }
            }

            counts.push_back({lang,1, lineCount, blankCount, commentCount, codeCount});
        }

        static bool IsBinary(const std::filesystem::path& filepath)
        {
            std::ifstream file(filepath, std::ios::binary);
            if (!file.is_open()) return false;

            char buffer[1024];
            file.read(buffer, sizeof(buffer));
            std::streamsize bytesRead = file.gcount();

            for (std::streamsize i = 0; i < bytesRead; ++i)
            {
                if (buffer[i] == '\0')
                {
                    return true;
                }
            }

            return false;
        }

        static void CountFile(const std::filesystem::path& sanitizedPath, std::vector<FileCount>& counts)
        {
            if (IsBinary(sanitizedPath)) return;

            LanguageInfo language = GetLanguage(sanitizedPath);

            std::string fileContents;

            std::ifstream filePath(sanitizedPath);
            if (!filePath.is_open())
            {
                KalaCLICore::AppendToPage("ERROR: Cannot reach: " + sanitizedPath.string());

                return;
            }

            int lines = 0;
            int blanks = 0;
            int comments = 0;
            int code = 0;

            // are we currently inside a multi line comment?
            bool inMulti = false;

            while (getline(filePath, fileContents))
            {
                // first char that is not whitespace
                size_t start = fileContents.find_first_not_of(" \t\r\n");

                bool isBlank = ( start == std::string::npos);

                // languages with no comment syntax this only has blank lines or code lines
                if (language.single.empty() && language.multiOpen.empty() )
                {
                    if (isBlank)
                    {
                        ++blanks;
                    }
                    else
                    {
                        ++code;
                    }
                }
                else
                {
                    if (isBlank)
                    {
                        ++blanks;
                    }
                    else
                    {
                        // scenario 1 << already inside a multi line comment started earlier >>
                        if (inMulti)
                        {
                            ++comments;

                            // checks for a closing comment indicator anywhere on the line
                            if (!language.multiClosed.empty() && fileContents.find(language.multiClosed) != std::string::npos)
                            {
                                inMulti = false;
                            }
                        }
                        // scenario 2 << line starts after an indentation with a singular line comment
                        else if (!language.single.empty() && fileContents.compare(start, language.single.size(), language.single) == 0)
                        {
                            ++comments;
                        }
                        // scenario 3 << line starts after an indentation with a multi line comment opener
                        else if (!language.multiOpen.empty() && fileContents.compare(start, language.multiOpen.size(), language.multiOpen) == 0)
                        {
                            ++comments;

                            // search after the opener to see if there's a close indicator on the same line
                            // if none is found stay in multi line mode for future lines
                            if (language.multiClosed.empty() || fileContents.find(language.multiClosed, start + language.multiOpen.size()) == std::string::npos)
                            {
                                inMulti = true;
                            }
                        }
                        else
                        {
                            code++;
                        }
                    }
                }

                ++lines;
        }

        CountCore::AddFile(counts, language.name, lines, blanks, comments, code);
        filePath.close();
        }
    };
}