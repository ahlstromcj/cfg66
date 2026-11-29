#if ! defined CFG66_UTIL_STRFUNCTIONS_HPP
#define CFG66_UTIL_STRFUNCTIONS_HPP

/*
 *  This file is part of cfg66.
 *
 *  cfg66 is free software; you can redistribute it and/or modify it under the
 *  terms of the GNU General Public License as published by the Free Software
 *  Foundation; either version 2 of the License, or (at your option) any later
 *  version.
 *
 *  cfg66 is distributed in the hope that it will be useful, but WITHOUT ANY
 *  WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 *  FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 *  details.
 *
 *  You should have received a copy of the GNU General Public License along
 *  with cfg66; if not, write to the Free Software Foundation, Inc., 59 Temple
 *  Place, Suite 330, Boston, MA  02111-1307  USA
 */

/**
 * \file          strfunctions.hpp
 *
 *    Provides the declarations for safe replacements for some C++
 *    file functions.
 *
 * \author        Chris Ahlstrom
 * \date          2018-11-23
 * \updates       2026-11-29
 * \version       $Revision$
 *
 *    Also see the strfunctions.cpp module.
 */

#include "cpp_types.hpp"                /* std::string, tokenization alias  */

#if ! defined CFG66_STRING_FORMAT_FUNCTION
#define CFG66_STRING_FORMAT_FUNCTION

#include <cstdio>                       /* std::snprintf() function         */
#include <memory>                       /* std::unique_ptr<> template class */

namespace util
{

/**
 *  This function comes, slightly modified to avoid throwing an exception,
 *  from:
 *
 * https://stackoverflow.com/questions/2342162/stdstring-formatting-like-sprintf
 *
 *  Extra space for '\0', but it won't be included in the result.
 *
 *  It is useful for C++11.  Once C++20 becomes common, the following could be
 *  used:
 *
\verbatim
 *      #include <format>
 *      std::string result = std::format("{} {}!", "Hello", "world");
\endverbatim
 */

/*
 *  Provides a function similar to asprintf(). It first gets the size
 *  of the result by passing nullptr and 0 as the destination buffer.
 *  It then allocates a buffer and does the actual writing.
 *  Compare to string_asnprintf() in the msgfunctions module.
 *
 *  Note that the V() macro must wrap std::string arguments.
 */

template<typename ... Args>
std::string string_format (const std::string & format, Args ... args)
{
    std::string result;
    int count { std::snprintf(nullptr, 0, format.c_str(), args ...) };
    std::size_t sz { std::size_t(count) };
    if (sz > 0)
    {
        std::unique_ptr<char []> buf(new (std::nothrow) char[sz + 1]);
        std::snprintf(buf.get(), sz + 1, format.c_str(), args ...);
        result = std::string(buf.get(), buf.get() + sz);
    }
    return result;
}

}               // namespace util

#endif  // CFG66_STRING_FORMAT_FUNCTION

namespace util
{

/**
 *  Lists of characters to trim from strings.
 */

const std::string CFG66_WHITE_CHARS       { " \t\r\n\v\f" };
const std::string CFG66_DIGIT_CHARS       = "0123456789";
const std::string CFG66_TRIM_CHARS        { " \t\r\n\v\f" };
const std::string CFG66_TRIM_CHARS_QUOTES { " \t\r\n\v\f\"'" };
const std::string CFG66_TRIM_CHARS_PATHS  { " /\\" };

/**
 *  Inline functions.  Simple tests for std::string::npos. Why? I dunno, less
 *  typing for the developer.
 */

inline bool
not_npos (std::string::size_type p)
{
    return p != std::string::npos;
}

inline bool
is_npos (std::string::size_type p)
{
    return p == std::string::npos;
}

/*
 * Global (free) string functions.
 */

extern std::string string_asprintf (std::string fmt, ...);
extern bool is_empty_string (const std::string & item);
extern std::string empty_string ();
extern bool is_questionable_string (const std::string & item);
extern const std::string & questionable_string ();
extern bool is_missing_string (const std::string & item);
extern bool contains (const std::string & original, const std::string & target);
extern bool contains (const std::string & original, char c);
extern bool starts_with
(
    const std::string & original,
    const std::string & target
);
extern bool starts_with (const std::string & original, char c);
extern std::string strip_comments (const std::string & item);
extern std::string strip_quotes (const std::string & item);
extern std::string next_quoted_string
(
    const std::string & source,
    std::string::size_type pos = 0
);
extern std::string next_bracketed_string
(
    const std::string & source,
    std::string::size_type pos = 0
);
extern std::string add_quotes (const std::string & item);
extern const std::string & double_quotes ();
extern bool strcompare (const std::string & a, const std::string & b);
extern bool strncompare
(
    const std::string & a,
    const std::string & b, std::size_t n = 0
);
extern bool strcasecompare
(
    const std::string & a,
    const std::string & b
);
extern bool strncasecompare
(
    const std::string & a,
    const std::string & b, std::size_t n = 0
);
extern std::string & ltrim
(
    std::string & str,
    const std::string & chars = CFG66_TRIM_CHARS
);
extern std::string & rtrim
(
    std::string & str,
    const std::string & chars = CFG66_TRIM_CHARS
);
extern std::string trim
(
    const std::string & str,
    const std::string & chars = CFG66_TRIM_CHARS
);
extern std::string string_replace
(
    const std::string & source,
    const std::string & target,
    const std::string & replacement,
    int n = (-1)
);
extern int hex_digit (char c);
extern std::string string_to_midi_bytes
(
    const std::string & s, std::size_t lim = 0
);
extern std::string midi_bytes_to_string (const std::string & s);
extern std::string expand_byte_vector
(
    const std::vector<unsigned char> & bytev,
    bool usehex = true
);
extern bool string_to_bool (const std::string & s, bool defalt = false);
extern bool string_to_bool_ex (const std::string & s);
extern bool string_to_time_signature
(
    const std::string & s,
    int & beats, int & width
);
extern std::string time_signature_string (int beats, int width);
extern bool string_to_int_pair
(
    const std::string & s,
    int & v1, int & v2,
    const std::string & delimiter = " "
);
extern bool extract_api_numbers
(
    const std::string & s,
    int & major, int & minor, int & patch,
    const std::string & delimiter = " "
);
extern double string_to_double
(
    const std::string & s,
    double defalt = 0.0,
    int rounding = 0
);
extern double string_to_double_ex (const std::string & s);
extern bool is_floating_string (const std::string & value);
extern std::string double_to_string (double value, int precision = 0);
extern float string_to_float
(
    const std::string & s, float defalt = 0.0, int rounding = 0
);
extern long string_to_long
(
    const std::string & s, long defalt = 0L, int base = 0
);
extern std::string long_to_string (long value, int base = 0);
extern unsigned long string_to_unsigned_long
(
    const std::string & s, unsigned long defalt = 0UL, int base = 0
);
extern unsigned string_to_unsigned
(
    const std::string & s, unsigned defalt = 0U, int base = 0
);
extern int string_to_int (const std::string & s, int defalt = 0, int base = 0);
extern std::string int_to_string (int value, int base = 0);
extern bool string_not_void (const std::string & s);
extern bool string_is_void (const std::string & s);
extern bool strings_match
(
    const std::string & target,
    const std::string & x
);
extern bool strings_match_ex            //////// NEW
(
    const std::string & target, const std::string & x
);
extern bool string_has_regex
(
    const std::string & s,
    std::string::size_type p = 0
);
extern std::string glob_to_regex (const std::string & globb);
extern bool string_ext_match
(
    const std::string & path,
    const std::string & ext
);
extern bool regex_match
(
    const std::string & rgx,
    const std::string & candidate,
    bool ignorecase
);
extern bool regex_match
(
    const std::string & rgx,
    const std::string & candidate
);
extern std::string tolower (const std::string & source);
extern std::string toupper (const std::string & source);
extern std::string bool_to_string (bool x, bool yesno = false);
extern char bool_to_char (bool x);
extern std::string pointer_to_string (void * ptr);
extern int tokenize_stanzas
(
    lib66::tokenization & tokens,
    const std::string & source,
    std::string::size_type bleft = 0,
    const std::string & brackets = ""
);
extern lib66::tokenization tokenize
(
    const std::string & source,
    const std::string & delimiters = " \t"
);
extern bool add_tokenpair
(
    lib66::tokenpairs & destination,
    const lib66::tokenization & t
);
extern lib66::tokenpairs tokenize_pairs
(
    const lib66::tokenization & source,
    const std::string & delimiters
);
extern std::string lookup_token_pair
(
    const lib66::tokenpairs & storage,
    const std::string & target
);
extern lib66::tokenization tokenize_quoted
(
    const std::string & source,
    const std::string & delimiters = " \t"
);
extern bool compare_tokenizations
(
    const lib66::tokenization & a,
    const lib66::tokenization & b
);
extern std::string simplify (const std::string & source);
extern bool get_continuation_line
(
    const std::string & in,
    std::string & out
);
extern bool make_continuation_lines
(
    const std::string & in,
    lib66::tokenization & out,
    std::size_t width = 72
);
extern std::wstring widen_string (const std::string & source);
extern std::string word_wrap
(
    const std::string & source,
    std::size_t margin  = 80,
    char commentchar    = 0
);
extern std::string hanging_word_wrap
(
    const std::string & source,
    std::size_t leftmargin   = 28,
    std::size_t rightmargin  = 80
);

extern std::string tokenization_to_string
(
    const lib66::tokenization & tokens,
    const std::string & separator = ""
);
extern std::string hex_to_unsigned_decimal (const std::string & hexstr);
extern std::string decimal_to_hex (const std::string & decstr);

extern std::string line_comments
(
    const std::string & source,
    char commentchar = 0
);
extern std::string first_sentence
(
    const std::string & source,
    std::size_t limit   = 72,
    char ender          = '.'
);
extern std::string shorten_long_string
(
    const std::string & source,
    int leng = 72
);
extern int count_character (const std::string & s, char target = '\n');
extern bool target_terminated (const std::string & s, char target = '\n');

/*--------------------------------------------------------------------------
 * Functions that support nsm66. From NSM's file module.
 *--------------------------------------------------------------------------*/

extern std::string simple_hash (const std::string & s);

/*--------------------------------------------------------------------------
 * Functions defined in the strconversions module, but also declared again
 * here for convenience.
 *--------------------------------------------------------------------------*/

extern std::string capitalize (const std::string & str);
extern std::string uncapitalize (const std::string & str);
extern std::string abbreviation                         /* short_version()  */
(
    std::string orig, std::string::size_type targetlength
);

}           // namespace util

#endif      // CFG66_UTIL_STRFUNCTIONS_HPP

/*
 * strfunctions.hpp
 *
 * vim: sw=4 ts=4 wm=4 et ft=cpp
 */
