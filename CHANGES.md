# KalaMake updates

## 2.1.0

### new features

- added "asm" standard, added "nasm" and "masm" compiler
- added support for java27
- zig requires "zig" standard, python requires "py" standard, assembly requires "asm" standard
- added support for compiling assembly, c, c++, rust and zig sources into obj and for putting obj files into source
- all links are ignored for assembly, c and c++ if building a static library 

### fixes

- fixed windows-gnu using correct linker if running via mingw (discovered by xavi99)
- fixed source discovery for non-c/cpp languages
- fixed zig files reaching the c/cpp backend
- fixed zig auto-assigning job count
- fixed zig "'links' not supported"
- fixed c/c++ zig compiler reaching into zig backend
- fixed rust linking for linux-gnu and linux-musl targets by using clang with lld
- added missing msvc target type to rust and zig
- can no longer pass link flags to static libraries for assembly, c and c++
- fixed zig library linking to correctly handle search directories and preserve explicit library paths
- fixed validation mode skipping job detection
- no longer resolving jobs before referenced compiler is resolved
- no longer silently accepting unknown categories

## 2.0.3

- do not force close non-existing reference, replace with empty string instead

## 2.0.2

- directly resolve os environment variable if used as reference

## 2.0.1

- doc fixes and cleanup
- build system cleanup
- fall back to os environment variable if reference is invalid

## 2.0.0

This is a parser-side rebuild from the ground up. The compiler flag generation stays identical. The biggest upgrade is that all field values can now be added to new lines, so youre not restricted to single-line fields and values.

The cli also gets a fresh new face - a tui-like terminal experience when you don't pass arguments after kalamake. Read more when typing `--help` once inside kalamake cli.

BREAKING CHANGES:

- #version 1.0 kmake scripts are no longer compatible, old kmake script versions must be bumped to #version 2.0
- all field values now require quotes, old kmake scripts must be converted
- the commands `list-profiles` and `clean` are no longer compatible with the new parser logic and they have been removed

Other changes:

- fixed invalid error 'Linux compiler is not allowed to add any non-MSVC target types'
- added system-level header support to headers in c/c++
- add linker flag '-fuse-ld=lld' if using clang/clang++ compiler and targeting windows-gnu on linux
- no longer adding linker flag '-Wl,-rpath,\\$ORIGIN' if on linux but targeting windows-gnu
- simplified build and dependency system
- ...

## 1.4

- added new command list-profiles: lists all available profiles in a .kmake file (by jake)
- added new command validate: checks if a .kmake file is valid without compiling (by jake)
- added new custom flag generate-symbols: creates a .pdb file for debug symbols (Windows) or embeds the symbols directly to the exe (Linux), only for MinSizeRel and Release mode, only for c/c++
- addded new custom flag no-console: does not show the console on Windows when launching an executable, only for C/C++
- added new target type windows-msvc: build as real msvc windows binary

- added missing static vs dynamic linking for C/C++ on windows for GCC, G++, Clang, Clang++ and Zig compilers
- added extension support for system libraries on linux with digits at the end like '.0'
- add missing rule for no links on zig and python
- fixed incorrect windows-gnu target triple
- build as .lib for c/c++ if build type is static and target triple is windows-gnu when on linux
- default to linux-gnu target type on linux and windows-msvc on windows
- can pass directories into links field
- removed "must not start with lib" from links in C/C++ on linux
- added missing c/c++ linker flag 'rdynamic' for debug/reldebug mode or if generate symbols is on to help with crash call stack

## 1.3

- added new compiler: zig
- added export-vscode-sln generation support for zig
- added new compiler: python (requires pyinstaller)
- added new custom flag export-java-sln for java - this creates both .classpath and .project
- added new compiler: python
- added new custom flag python-one-file
- added new compiler: rust
- fixed msvc-static-runtime not being blocked in Java, also blocked it in Zig, Python and Rust
- compile and link flags are allowed to use quotes
- can use variables with just $ at their start and with no brackets (example: $ORIGIN) as long as they dont contain a starting curly bracket
- fixed global profile creating a nameless task and launch profile for export-vscode-sln
- added missing standard check for C/C++ and Java
- removed support for C++ standards c++98, c++03 and c++11
- fixed zig using c instead of correct cc for compiling C
- fixed gcc and g++ compilers not creating .lib file in shared mode on Windows

## 1.2

- removed (somehow still) leftover clatest that isnt supported
- fixed c/cpp headers not correctly contributing to deciding if compilation should happen
- added exclusion support for sources and links so individual files or entire dirs can be excluded
- improved ignored source file rules to better handle different cases
- target project is rebuilt if its kmake file is newer than its object files or output file
- improved command param count detection, no longer giving error for invalid param count
- display --help when directly launching kalamake
- added --clean command which removes all found build paths from project file
- fixed issues with "," not working between paths in some
- added new compiler: java
- added new standards: java8 - java26
- added new custom flags: 'package-jar', 'java-win-console'

## 1.1

- removed unsupported standards: clatest, c++latest
- fixed compile_commands.json directory field value to point at the root dir instead of the obj file
- compile_commands.json will be moved to root project dir instead of each build dir
- added prebuildaction - you can now do actions before generation, compilation or linking even starts
- added better explanation why compiler and linker skipped their tasks
- only get header timestamps once during compilation instead of per object
- removed linux and windows from targettype and added linux-gnu, linux-musl and windows-gnu, removed dumb custom flag use-clang-zig-msvc
- added proper cl compiler support on windows by requiring the user to pass vcvars64.bat or similar before calling kalamake if using cl compiler
