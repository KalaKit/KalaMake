# 2.1.1

- fixed newlining for ascii characters while in terminal mode
- removed autowrap manipulation which caused odd issues in headless vs terminal mode with wrap states

# 2.1.0

- fixed quoted text not working the same in terminal mode as it does in headless mode
- fixed setwrapmode not being respected
- added toggle to display all typed text, commands or none at all

# 2.0.0

- registry overhaul
- simplified build and dependency system
- added TUI framework
- kalacli no longer owns the main loop, user must provide it
