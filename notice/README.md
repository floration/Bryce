# Notice watcher

A tiny Win32 program that pops up a Windows message box with the contents of
`NOTICE.txt` every time that file changes. Builds and agent threads write to
`NOTICE.txt` to tell you something is ready to playtest.

- `build.bat` builds `notice_watcher.exe` (MinGW g++, no external libs).
- `run.bat` starts it in the background (single instance).
- `install-startup.bat` adds a Startup-folder shortcut so it runs at login, and starts it.
- `uninstall-startup.bat` removes the shortcut and stops it.

To send a notice, overwrite `notice/NOTICE.txt` with the message (UTF-8). An
unchanged or empty file shows nothing.
