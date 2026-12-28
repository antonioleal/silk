// Silk - translations of the interface text (see i18n.h).
#include "i18n.h"

#include <cctype>
#include <clocale>
#include <cstring>
#include <filesystem>
#include <libintl.h>
#include <unistd.h>

#ifndef SILK_LOCALEDIR
#define SILK_LOCALEDIR "/usr/share/locale"
#endif

namespace silk {

namespace {

std::string gettextOne(const char* text) { return dgettext("silk", text); }
std::string gettextPlural(const char* one, const char* many, unsigned long n) {
    return dngettext("silk", one, many, n);
}

Translator& current() {
    static Translator t{gettextOne, gettextPlural};
    return t;
}

} // namespace

std::string tr(const char* text) { return current().one(text); }
std::string trn(const char* one, const char* many, unsigned long n) { return current().plural(one, many, n); }

void setTranslator(const Translator& t) {
    current() = t.one && t.plural ? t : Translator{gettextOne, gettextPlural};
}

std::string localeDir() {
    static const std::string dir = [] {
        char buf[4096];
        ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
        if (n > 0) {
            buf[n] = 0;
            std::filesystem::path here = std::filesystem::path(buf).parent_path() / "locale";
            std::error_code ec;
            if (std::filesystem::is_directory(here, ec)) return here.string();
        }
        return std::string(SILK_LOCALEDIR);
    }();
    return dir;
}

void initTerminalTranslations() {
    std::setlocale(LC_CTYPE, "");
    std::setlocale(LC_MESSAGES, "");
    bindtextdomain("silk", localeDir().c_str());
    bind_textdomain_codeset("silk", "UTF-8");
}

std::initializer_list<const char*> translatedLanguages() {
    static const std::initializer_list<const char*> langs = {"de", "es", "fr", "it", "pt"};
    return langs;
}

const char* nativeLanguageName(const std::string& code) {
    if (code == "de") return "Deutsch";
    if (code == "es") return "Español";
    if (code == "fr") return "Français";
    if (code == "it") return "Italiano";
    if (code == "pt") return "Português";
    return "English";
}

std::string formatArgs(const std::string& f, std::initializer_list<std::string> args) {
    std::string out;
    size_t next = 0;
    const std::string* a = args.begin();
    for (size_t i = 0; i < f.size(); ++i) {
        if (f[i] != '%' || i + 1 == f.size()) {
            out += f[i];
            continue;
        }
        if (f[i + 1] == '%') {
            out += '%';
            ++i;
            continue;
        }
        size_t j = i + 1, index = next++;
        size_t k = j;
        while (k < f.size() && std::isdigit((unsigned char)f[k])) ++k;
        if (k > j && k < f.size() && f[k] == '$') {   // %2$s
            index = std::stoul(f.substr(j, k - j)) - 1;
            --next;
            j = k + 1;
        }
        // flags, width, length modifiers, then the conversion letter
        while (j < f.size() && std::strchr("-+ #0123456789.hlzjt", f[j])) ++j;
        if (j == f.size()) {   // not a conversion: keep it as it is
            out += f.substr(i);
            break;
        }
        if (index < args.size()) out += a[index];
        i = j;
    }
    return out;
}

} // namespace silk
