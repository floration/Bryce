// The string table: every piece of text the player reads is written in English in the source, wrapped in TR("...")
// (or TRF("...", args) for printf-style text). The English is the key: a language file maps each English string to
// its translation, and anything a language leaves out stays English. Language files are UTF-8 text:
//
//   @language Deutsch            the name shown in the settings (in the language itself)
//   en: Play selected world      the English, exactly as in the source (\n for a line break)
//   tr: Ausgewählte Welt spielen the translation (empty: not translated yet)
//
// They are built into the exe (src/bryce.rc, lang/<code>.txt) and also read from a lang\ folder next to the exe or
// next to the saves, so a translator can drop in a file and see it at once (it replaces a built-in one of the same
// name). tools/strings.py lists every TR("...") in the source into lang/template.txt and adds new strings to each
// language file. Printf conversions (%d, %s, %.1f...) must stay the same and in the same order, or the line is
// ignored (the English shows).
#pragma once
#include <string>
#include <vector>

const char* TR(const char* en);
std::string TR(const std::string& en);
// TR(fmt), then printf-formatted.
// Marks a string for the string table where it is written (in a table, say) and translated later with TR().
#define TRN(s) s

std::string TRF(const char* fmt, ...)
#ifdef __GNUC__
    __attribute__((format(printf, 1, 2)))
#endif
    ;

struct LangInfo { std::string code, name; };
std::vector<LangInfo> langList();       // English ("") first, then every language found, by name
bool langLoad(const std::string& code); // "" = English; false if the language isn't there (English is used)
extern std::string g_lang;              // the language in use ("" = English); kept in settings.ini
const char* langName();                 // the language in use, in itself
int langCount();                        // how many strings the language in use translates
extern std::string g_langDir;           // (set at start-up) the saves' folder, whose lang\ folder is read too
extern void (*g_langLog)(const char* line);  // (set at start-up) where lang.cpp's notes go (bryce_log.txt)
