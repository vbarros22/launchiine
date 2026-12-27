#pragma once

#include <string>

//! The menu's own texts in the console language (cafe.language). English is the key and the
//! fallback: a text or a language without a translation is shown in English.
//! Translations: French, German, Italian, Spanish, Portuguese (see Lang.cpp).
namespace Lang {
    //! the translation of an English text, or the text itself
    const char *tr(const char *english);

    //! tr() of a text with one "%s", filled in with arg
    std::string trf(const char *english, const std::string &arg);
} // namespace Lang
