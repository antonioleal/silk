// Silk - translations of the interface text (gettext domain "silk", the
// catalogs are in po/). The graphical interface uses wxWidgets' own
// translations, in the language chosen in Preferences; the terminal mode
// uses GNU gettext and follows LANG / LANGUAGE. The tools' output and the
// settings files stay as they are.
#pragma once

#include <initializer_list>
#include <string>
#include <type_traits>

// Marks a text for translation where it is defined (a table); it is
// translated where it is used, with tr(). (wxWidgets defines the same.)
#ifndef N_
#define N_(text) text
#endif

namespace silk {

// The text in the user's language (the English text when there is no
// translation). Marked for xgettext as tr() and trn().
std::string tr(const char* text);
// The same for a text with a number: one for n == 1, many otherwise (the
// language's own plural rules when translated).
std::string trn(const char* one, const char* many, unsigned long n);

// Who translates: the GUI installs wxWidgets' translations; by default GNU
// gettext (terminal mode, tests), also set again by an empty Translator.
struct Translator {
    std::string (*one)(const char*);
    std::string (*plural)(const char*, const char*, unsigned long);
};
void setTranslator(const Translator& t);

// Terminal mode: the locale's messages (LC_MESSAGES and LC_CTYPE only, so
// numbers keep their C format) and the catalog directory.
void initTerminalTranslations();

// Where the catalogs are: <dir>/<lang>/LC_MESSAGES/silk.mo. A "locale"
// directory next to the program (a build tree) is used when it exists,
// otherwise the installed one.
std::string localeDir();

// The languages Silk has a catalog for, besides English ("de", "es", ...).
std::initializer_list<const char*> translatedLanguages();
// A language's name in its own language ("pt" -> "Português"); English for "en".
const char* nativeLanguageName(const std::string& code);

// printf-like formatting of translated texts: %s, %d, %u, %zu, %ld, ... all
// take the next argument as text, %1$s ... take the numbered one (so a
// translation can change the order), %% is a percent sign.
std::string formatArgs(const std::string& fmt, std::initializer_list<std::string> args);

inline std::string fmtArg(const std::string& s) { return s; }
inline std::string fmtArg(const char* s) { return s ? s : ""; }
template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
std::string fmtArg(T v) {
    return std::to_string(v);
}

template <typename... A>
std::string fmt(const std::string& f, const A&... a) {
    return formatArgs(f, {fmtArg(a)...});
}

} // namespace silk
