/*
 *  This file is part of cfg66.
 *
 *  seq24 is free software; you can redistribute it and/or modify it under the
 *  terms of the GNU General Public License as published by the Free Software
 *  Foundation; either version 2 of the License, or (at your option) any later
 *  version.
 *
 *  seq24 is distributed in the hope that it will be useful, but WITHOUT ANY
 *  WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 *  FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 *  details.
 *
 *  You should have received a copy of the GNU General Public License along
 *  with seq24; if not, write to the Free Software Foundation, Inc., 59 Temple
 *  Place, Suite 330, Boston, MA  02111-1307  USA
 */

/**
 * \file          strfunctions.cpp
 *
 *    Provides the implementations for safe replacements for the various C
 *    file functions.
 *
 * \library       cfg66 application
 * \author        Chris Ahlstrom
 * \date          2018-11-24
 * \updates       2026-11-29
 * \version       $Revision$
 *
 *    We basically include only the functions we need for Seq66, not
 *    much more than that.  These functions are adapted from our xpc_basic
 *    project.
 */

#include <algorithm>                    /* std::find_if() function          */
#include <cctype>                       /* std::toupper() function, etc.    */
#include <climits>                      /* INT_MAX and its ilk              */
#include <cmath>                        /* std::floor(), std::pow()         */
#include <cstdarg>                      /* see "man stdarg(3)"              */
#include <cstring>                      /* std::memcmp() function           */
#include <regex>                        /* std::regex                       */
#include <stdexcept>                    /* std::invalid_argument            */

#include "util/strfunctions.hpp"        /* free functions in util n'space   */

#if defined PLATFORM_WINDOWS
#include <windows.h>                    /* ::MultiByteToWideChar()          */
#endif

namespace util
{

/**
 *  Yet another variation on formatting. Compare to formatted() in
 *  the msgfunctions module and string_format() in the header file.
 */

std::string
string_asprintf (std::string fmt, ...)
{
    std::string result;
    va_list args;
    va_start(args, fmt);                /* vs fmt.c_str()                   */

    va_list temp_args;
    va_copy(temp_args, args);

    int sz { std::vsnprintf(nullptr, 0, V(fmt), temp_args) + 1 };
    va_end(temp_args);
    if (sz > 0)
    {
        std::vector<char> dest(sz);
        (void) std::vsnprintf(dest.data(), dest.size(), V(fmt), args);
        result = std::string(dest.data(), dest.size() - 1);
    }
    va_end(args);
    return result;
}

/**
 *  Returns double quotes as a string.
 */

const std::string &
double_quotes ()
{
    static const std::string s_double_quotes { std::string("\"\"") };
    return s_double_quotes;
}

/**
 *  Returns "" as a string for external callers.
 */

std::string
empty_string ()
{
    return double_quotes();
}

/**
 *  Provides a way to work with a visible empty string (e.g. in a
 *  configuration file).  This function returns true if the string really is
 *  empty, or just contains two double quotes ("").
 *  See the add_quotes() and double_quotes() functions.
 */

bool
is_empty_string (const std::string & item)
{
    return item.empty() || item == double_quotes();
}

const std::string &
questionable_string ()
{
    static const std::string s_question_mark { "?" };
    return s_question_mark;
}

bool
is_questionable_string (const std::string & item)
{
    return item == questionable_string();
}

bool
is_missing_string (const std::string & item)
{
    return is_empty_string(item) || is_questionable_string(item);
}

/**
 *  Indicates if one string can be found within another.  Doesn't force the
 *  caller to use size_type.
 */

bool
contains (const std::string & original, const std::string & target)
{
    auto pos { original.find(target) };
    return pos != std::string::npos;
}

bool
contains (const std::string & original, char c)
{
    auto pos { original.find(c) };
    return pos != std::string::npos;
}

bool
starts_with (const std::string & original, const std::string & target)
{
    auto pos { original.find(target) };
    return pos == 0;
}

bool
starts_with (const std::string & original, char c)
{
    auto pos { original.find(c) };
    return pos == 0;
}

/**
 *  Strips the comments from a string.  The algorithm moves to the "#"
 *  character, backs up to the first non-space before that character, and
 *  removes all characters after that character.  We also want to be able to
 *  have "#" in quotes be preserved.
 *
 * \param item
 *      Provides the string to be comment-stripped.
 *
 * \return
 *      Returns the string data from the first non-space to the last
 *      non-space before the hash-tag.
 */

std::string
strip_comments (const std::string & item)
{
    std::string result { item };
    auto hashpos { result.find_first_of("#") };
    auto qpos { result.find_first_of("\"'") };
    if (qpos != std::string::npos)
    {
        char quotechar[2] { 'x', 0 };
        quotechar[0] = result[qpos];

        auto qpos2 { result.find_first_of(quotechar, qpos + 1) };
        if (qpos2 != std::string::npos)
        {
            if (hashpos > qpos2)
                result = result.substr(0, hashpos);
        }
        else
            result = result.substr(0, hashpos);
    }
    else
    {
        if (hashpos != std::string::npos)
            result = result.substr(0, hashpos);
    }
    result = trim(result);              /* CFG66_TRIM_CHARS is the default  */
    return result;
}

/**
 *  Gets the next quoted string.
 */

std::string
next_quoted_string (const std::string & source, std::string::size_type pos)
{
    std::string result;
    auto lpos { source.find_first_of(double_quotes(), pos) };
    if (lpos != std::string::npos)
    {
        auto rpos { source.find_first_of(double_quotes(), lpos + 1) };
        if (rpos != std::string::npos)
        {
            std::size_t len { std::size_t(rpos - lpos - 1) };
            if (len > 0)
                result = source.substr(lpos + 1, len);
        }
    }
    return result;
}

/**
 *  Gets the next bracket string.  It looks for sqaure brackets instead of
 *  double quotes, and it trims space at each end of the string.
 */

std::string
next_bracketed_string
(
    const std::string & source,
    std::string::size_type pos
)
{
    std::string result;
    auto lpos { source.find_first_of("[", pos) };
    if (lpos != std::string::npos)
    {
        auto rpos { source.find_first_of("]", lpos + 1) };
        if (rpos != std::string::npos)
        {
            std::size_t len { std::size_t(rpos - lpos - 1) };
            if (len > 0)
                result = trim(source.substr(lpos + 1, len));
        }
    }
    return result;
}

/**
 *  Strips single- or double-quotes from a string.  Meant mainly for removing
 *  quotes around a file-name, so it works only if the first character is a
 *  quote, and the last character is a quote.
 *
 * \param item
 *      The string to be massaged.
 *
 * \return
 *      The string without quotes.  If it didn't have any, the string
 *      should be unchanged.
 */

std::string
strip_quotes (const std::string & item)
{
    std::string result;
    if (! item.empty())
    {
        result = item;
        auto fpos { result.find_first_of("\"") };
        if (fpos == 0)
        {
            auto lpos { result.find_last_of("\"") };
            auto end_index { result.length() - 1 };
            if (lpos != std::string::npos && lpos == end_index)
                result = result.substr(1, end_index - 1);
        }
        else
        {
            fpos = result.find_first_of("'");
            if (fpos == 0)
            {
                auto lpos { result.find_last_of("'") };
                auto end_index { result.length() - 1 };
                if (lpos != std::string::npos && lpos == end_index)
                    result = result.substr(1, end_index - 1);
            }
        }
    }
    return result;
}

/**
 *  Wraps a string in double-quotes.  It works only if the first character is
 *  not a quote, and the last character is not a quote.
 *
 * \param item
 *      The string to be massaged.
 *
 * \return
 *      The string with double-quotes.  If it already had them, the string
 *      should be unchanged.  If the string was empty, a string consisting of
 *      two double-quotes is returned.
 */

std::string
add_quotes (const std::string & item)
{
    std::string result { item };
    if (result.empty())
    {
        result = double_quotes();
    }
    else
    {
        bool quoted { false };
        auto pos0 { result.find_first_of("\"") };
        auto pos1 { result.find_last_of("\"") };
        if (pos0 != std::string::npos && pos1 != std::string::npos)
        {
            if (pos1 != pos0)
                quoted = pos0 == 0 && pos1 == result.length() - 1;
        }
        if (! quoted)
            result = "\"" + item + "\"";
    }
    return result;
}

/**
 *  Basically strcmp() for std::string, with only a boolean return
 *  code.
 */

bool
strcompare (const std::string & a, const std::string & b)
{
    bool result { ! a.empty() && ! b.empty() };
    if (result)
        result = a == b;

    return result;
}

/**
 *  Compares two strings for equality up to the given length.  Unlike
 *  std::string::compare(), it returns only a boolean.  Meant to be a simpler
 *  alternative, and analogous to strncmp().  The comparison function was
 *  std::string::compare(), but it's semantics don't quite work here.
 *
 *  We want to see if the "comparing" string matches the "compared" string up
 *  to n characters or to the full length of the compared string.
 *
 * ca 2026-02-20: This test is always true, so no longer done.
 *
 *      if (n <= a.length() && b.length() >= n) // e.g. "xxx" and "xxxa"
 *
 * \param a
 *      Provides the "compared" string. False is returned if it is empty.  It
 *      is the "target", the string whose contents we want to match.  It is
 *      generally the shorter of the two strings, but no promises.
 *
 * \param b
 *      Provides the "comparing" string. False is returned if it is empty.  It
 *      is the "source" string, the string whose contents we want to
 *      determine if it matches the "target" string.
 *
 * \param n
 *      Provides the number of characters in the "comparing" string (parameter
 *      \a a) that must match.  If equal to 0 (the default value), then the
 *      minimum of the lengths of a and b is used. This can be bad for
 *      option detection if the user-provided option is longer than any
 *      application option. For example, if the user provides
 *      "--hello", it could match the option "--hell".
 *
 * \return
 *      Returns true if the strings compare identically for the first \a n
 *      characters, but see \a n above. Returns false otherwise, including
 *      when n > a.length().
 */

bool
strncompare (const std::string & a, const std::string & b, std::size_t n)
{
    bool result { ! a.empty() && ! b.empty() };
    if (result)
    {
        if (n == 0)
            n = std::min(a.length(), b.length());

#if defined USE_SLOW_CODE
        for (std::size_t i = 0; i < n; ++i)
        {
            if (a[i] != b[i])
            {
                result = false;
                break;
            }
        }
#else
        result = std::memcmp(a.data(), b.data(), n) == 0;
#endif
    }
    return result;
}

/**
 *  Performs a case-insensitive comparison of two characters.
 *
 * \return
 *      Returns true if the characters match via the std::toupper() call.
 */

static inline bool
casecompare (char a, char b)
{
    return
    (
        std::toupper(static_cast<unsigned char>(a)) ==
            std::toupper(static_cast<unsigned char>(b))
    );
}

/**
 *  Performs a case-insensitive comparison of two strings.
 *
 * \return
 *      Returns true if the strings match via the casecompare() call.  The
 *      strings must be the same length.
 */

bool
strcasecompare (const std::string & a, const std::string & b)
{
    return
    (
        (a.size() == b.size()) &&
            std::equal(a.begin(), a.end(), b.begin(), casecompare)
    );
}

/**
 *  This function is strncompare() using the casecompare() function.
 */

bool
strncasecompare (const std::string & a, const std::string & b, std::size_t n)
{
    bool result { ! a.empty() && ! b.empty() };
    if (result)
    {
        if (n == 0)
            n = std::min(a.length(), b.length());

        for (std::size_t i = 0; i < n; ++i)
        {
            result = casecompare(a[i], b[i]);
            if (! result)
                break;
        }
    }
    return result;
}

/*
 * There are implementations of these functions using the std::find_if()
 * algorithm, but the implementations here seem simpler and more flexible.
 */

/**
 *  Left-trims a set of characters from the string.
 *
 * \param str
 *      The prospective string to be trimmed.  It must be a reference, and
 *      must be non-const.
 *
 * \param chars
 *      The set of characters to be trimmed.  Defaults to CFG66_TRIM_CHARS
 *      (" \t\n\v\f\r").  Another macro available is CFG66_TRIM_CHARS_QUOTES
 *      (" \t\n\v\f\r\"'") which adds the double- and single-quote
 *      characters.
 *
 * \return
 *      Returns a reference to the string that was left-trimmed.
 */

std::string &
ltrim (std::string & str, const std::string & chars)
{
    str.erase(0, str.find_first_not_of(chars));
    return str;
}

/**
 *  Right-trims a set of characters from the string.  Similar to the ltrim()
 *  function.
 *
 * \param str
 *      The prospective string to be trimmed.  It must be a reference, and
 *      must be non-const.
 *
 * \param chars
 *      The set of characters to be trimmed.
 *
 * \return
 *      Returns a reference to the string that was right-trimmed.
 */

std::string &
rtrim (std::string & str, const std::string & chars)
{
    str.erase(str.find_last_not_of(chars) + 1);
    return str;
}

/**
 *  Left-right-trims a set of characters from the string.  Similar to the
 *  ltrim() and rtrim() functions combined.
 *
 * \param str
 *      The prospective string to be trimmed.  It must be a reference, and
 *      must be non-const.
 *
 * \param chars
 *      The set of characters to be trimmed.  The default is CFG66_TRIM_CHARS,
 *      which is white-space characters.
 *
 * \return
 *      Returns a reference to the string that was left-right-trimmed.
 */

std::string
trim (const std::string & str, const std::string & chars)
{
    std::string result { str };
    (void) ltrim(rtrim(result, chars), chars);
    return result;
}

/**
 *  Replaces the first n occurrences of a sub-string with the specified string.
 *
 * \param source
 *      Provides the original string to be modified.
 *
 * \param target
 *      Provides the sub-string to be replaced.
 *
 * \param replacement
 *      Provides the replacement for the substring.
 *
 * \param n
 *      Indicates how many occurrences to replace.  The default value is -1,
 *      which means to replace all of them.
 *
 * \return
 *      Returns the modified copy of the string, with the replacement made.
 *      If the target string was not found in the source, the source string
 *      should be unchanged.
 */

std::string
string_replace
(
    const std::string & source,
    const std::string & target,
    const std::string & replacement,
    int n
)
{
    std::string result { source };
    auto targetsize { target.size() };
    auto targetloc { result.find(target) };
    while (targetloc != std::string::npos)
    {
        (void) result.replace(targetloc, targetsize, replacement);
        targetloc = result.find(target);
        if (n > 0)
        {
            --n;
            if (n == 0)
                break;
        }
    }
    return result;
}

#if defined USE_HAS_DIGIT                   /* we now use try/catch         */

static bool
has_digit (const std::string & s, bool floating = false)
{
    bool result { false };
    if (! s.empty())
    {
        int count { 0 };
        for (const auto c : s)
        {
            if (c == '-' || c == '+')
            {
                if (count++ == 0)
                    continue;               /* skip leading sign character  */
                else
                    break;                  /* end the search               */
            }
            if (floating && c == '.')
            {
                if (count++ == 0)
                    continue;               /* skip leading decimal point   */
                else
                    break;                  /* end the search               */
            }
            if (std::isdigit(c))
            {
                result = true;
                break;
            }
            else if (std::isspace(c))
            {
                count = 0;
                continue;
            }
            else
                break;
        }
    }
    return result;
}

#endif

/**
 *  A useful function for the midi_bytes-to-from-string functions below.
 *
 * \param c
 *      Provides a hexadecimal digit. This must be a number or a lower-case
 *      hex digit.
 *
 * \return
 *      Returns the value of the hexadecimal digit.  If not a hex digit,
 *      then (-1) is returned.
 */

int
hex_digit (char c)
{
    static std::string s_hex_digits { "0123456789abcdef" };
    int result { -1 };
    auto pos { s_hex_digits.find_first_of(c) };
    if (pos != std::string::npos)
        result = int(pos);

    return result;
}

/**
 *  This pair of functions work to make sure that all ASCII characters in
 *  the string are restricted to the range of 0 to 127.  This is done by
 *  encoding characters of value 128 to 255 in the format "\xx" where "xx" is
 *  two hexadecimal digits. For simplicity the x's are always lower-case.
 *  They are also zero-padded to two bytes.
 *
 * \param s
 *      Provides the string to be "midi-ized".
 *
 * \param limit
 *      Provides the maximum number of characters allowed in the converted
 *      string.  Defaults to 0, which means "no limit", i.e. a very large
 *      value.
 */

std::string
string_to_midi_bytes (const std::string & s, std::size_t limit)
{
    int maximum { limit == 0 ? INT_MAX : int(limit) };
    std::string result;
    for (const auto c : s)
    {
        unsigned char b { (unsigned char) (c) };    /* if bigger than 127   */
        if (b > 127)
        {
            if (maximum >= 3)
            {
                char tmp[4];
                int count { snprintf(tmp, sizeof tmp, "\\%02x", b) };
                maximum -= count;
                result += tmp;
            }
            else
                break;
        }
        else
        {
            result.push_back(c);
            if (--maximum == 0)
                break;
        }
    }
    return result;
}

std::string
midi_bytes_to_string (const std::string & s)
{
    auto bslashpos { s.find_first_of("\\") };
    if (bslashpos != std::string::npos)
    {
        std::string result;
        bool slashed { false };

        /*
         * int sum = 0;
         */

        int hexcount { 0 };
        for (const auto c : s)
        {
            if (slashed)
            {
                int value { hex_digit(c) };
                if (value >= 0)
                {
                    ++hexcount;
                    if (hexcount == 1)
                    {
                        /*
                         *     sum += value * 16;
                         */
                    }
                    else if (hexcount == 2)
                    {
                        result.push_back(c);
                        slashed = false;
                        hexcount = 0;
                    }
                }
                else
                {
                    result.push_back(c);
                    slashed = false;
                    hexcount = 0;
                }
            }
            else
            {
                if (c == '\\')
                    slashed = true;
                else
                    result.push_back(c);
            }
        }
        return result;
    }
    else
        return s;
}

std::string
expand_byte_vector
(
    const std::vector<unsigned char> & vbytes,
    bool usehex
)
{
    std::string result;
    int count { -1 };
    const char * fmt { usehex ? "0x%02x" : "%u" };
    for (auto b : vbytes)
    {
        char tmp [8];
        if (++count> 0)
            result.push_back(' ');

        (void) snprintf(tmp, sizeof tmp, fmt, unsigned(b));
        result += tmp;
    }
    return result;
}

/**
 *  Converts a string value to a boolean.  Note that an empty string returns
 *  the default value, which is false if the caller does not supply a default
 *  parameter.
 *
 * \param s
 *      The string representing the value. "1", "true", "on", and "yes" are
 *      true, all other values are false.  Capitalized versions checked.
 *
 * \param defalt
 *      The desired default for an empty string.  The default \a defalt value
 *      is false.
 */

bool
string_to_bool (const std::string & s, bool defalt)
{
    return s.empty() ? defalt :
    (
        s == "1" || s == "true" || s == "on" || s == "yes"
    );
}

bool
string_to_bool_ex (const std::string & s)
{
    return string_to_bool(s, false);
}

bool
string_to_int_pair
(
    const std::string & s,
    int & v1, int & v2,
    const std::string & delimiter
)
{
    bool result { s.find_first_of(delimiter) != std::string::npos };
    if (result)
    {
        lib66::tokenization numbers { tokenize(s, delimiter) };
        result = numbers.size() == 2;
        if (result)
        {
            result = std::isdigit(numbers[0][0]) && std::isdigit(numbers[1][0]);
            if (result)
            {
                v1 = string_to_int(numbers[0]);
                v2 = string_to_int(numbers[1]);
            }
        }
    }
    return result;
}

bool
extract_api_numbers
(
    const std::string & s,
    int & major, int & minor, int & patch,
    const std::string & delimiter
)
{
    bool result { s.find_first_of(delimiter) != std::string::npos };
    if (result)
    {
        lib66::tokenization numbers { tokenize(s, delimiter) };
        if (numbers.size() >= 2)
        {
            major = string_to_int(numbers[0]);
            minor = string_to_int(numbers[1]);
        }
        if (numbers.size() == 3)
            patch = string_to_int(numbers[2]);
        else
            patch = 0;
    }
    else
    {
        int i = string_to_int(s, 99999);
        result = i < 99999;
        if (result)
        {
            major = i;
            minor = 0;
            patch = 0;
        }
    }
    return result;
}

bool
string_to_time_signature (const std::string & s, int & beats, int & width)
{
    return string_to_int_pair(s, beats, width, "/");
}

std::string
time_signature_string (int beats, int width)
{
    std::string result;
    if (beats > 0 && width > 0)         /* could also test for <= 32        */
    {
        char temp[32];
        (void) snprintf(temp, sizeof temp, "%d/%d", beats, width);
        result = temp;
    }
    return result;
}

/**
 *  Converts a string to a double value.  This function bypasses characters
 *  until it finds a digit (whether part of the number or a "0x" construct),
 *  and then converts it.  The strtol() function is used with a base of 0 so
 *  that decimal, hexadecimal, and octal values can all be parsed.
 *
 *  This function is the base implementation for string_to_int() as well.
 *
 * \param s
 *      Provides the string to convert to a double value. Integers, numbers
 *      with a decimal point, and simple, but strictly formatted, fractions
 *      (e.g. "1/4") are supported.
 *
 * \param defalt
 *      The desired default for an empty string.  The default \a defalt value
 *      is 0.0.
 *
 * \param rounding
 *      If not 0 (the default), then round the value to the given number of
 *      decimal places.  This prevents values with messy extra digits past the
 *      decimal.
 *
 * \return
 *      Returns the signed long integer value represented by the string.
 *      If the string is empty or has no digits, then 0.0 is returned.
 */

double
string_to_double (const std::string & s, double defalt, int rounding)
{
    double result { defalt };
    if (! s.empty())
    {
        try
        {
            int beats, width;
            bool is_time_sig { string_to_time_signature(s, beats, width) };
            if (is_time_sig)
            {
                double numerator { double(beats) };
                double denominator { double(width) };
                result = numerator / denominator;
            }
            else
                result = std::stod(s, nullptr);

            if (rounding > 0)
            {
                double power { std::pow(10.0, rounding) };
                result = std::floor(result * power) / power;
            }
        }
        catch (std::invalid_argument const &)
        {
            // no code
        }
    }
    return result;
}

double
string_to_double_ex (const std::string & s)
{
    return string_to_double(s, 0.0, 0);
}

/**
 *  Checks a string to see if it could be a floating point value.  This status
 *  requires nothing but digits plus a comma or a decimal point.  The latter
 *  are necessary, otherwise the string is an integer.  We trim the left/right
 *  spaces; any space in between invalidates the check. This is not a robust
 *  check, requiring some smarts on the caller.
 */

bool
is_floating_string (const std::string & value)
{
    bool result { false };
    std::string trimmed { trim(value) };
    if (trimmed.find_first_of(" ") == std::string::npos)
    {
        /*
         * Find the first non-digit character. Then check if a non-digit
         * character was found.
         */

        auto it
        {
            std::find_if
            (
                value.begin(), value.end(),
                [] (char c) { return ! std::isdigit(c); }
            )
        };
        if (it != value.end())
        {
            if (*it == ',' || *it == '.')
                result = true;
        }
    }
    return result;
}

/**
 *  Converts a floating point value to a string. The function std::to_string()
 *  always puts six digits after the decimal point, which is not neat.
 *
 * \param value
 *      The floating point value to convert to a string
 *
 * \param precision
 *      If not zero, then the number of digits emitted is given by this
 *      number. If 0 (or less than 0), then the "%g" format specifier is
 *      used.
 *
 * \return
 *      Returns the value as a string.
 */

std::string
double_to_string (double value, int precision)
{
    char temp[32];
    if (precision == 0)
        (void) snprintf(temp, sizeof temp, "%g", value);
    else
        (void) snprintf(temp, sizeof temp, "%*g", precision, value);

    return std::string(temp);
}

float
string_to_float (const std::string & s, float defalt, int rounding)
{
    return float(string_to_double(s, double(defalt), rounding));
}

/**
 *  Converts a string to a signed long value.  This function bypasses
 *  characters until it finds a digit (whether part of the number or a "0x"
 *  construct), and then converts it.  The strtol() function is used with a
 *  base of 0 so that decimal, hexadecimal, and octal values can all be
 *  parsed.
 *
 *  This function is the base implementation for string_to_int() as well.
 *
 * \param s
 *      Provides the string to convert to a signed long integer.
 *
 * \param defalt
 *      The desired default for an empty string. The default \a defalt value
 *      is 0.
 *
 * \param base
 *      If not 0 (the default), this numeric base is used to make the
 *      conversion.
 *
 * \return
 *      Returns the signed long integer value represented by the string.
 *      If the string is empty or has no digits, then the default value is
 *      returned.
 */

long
string_to_long (const std::string & s, long defalt, int base)
{
    long result { defalt };
    if (! s.empty())
    {
        try
        {
            result = std::stol(s, nullptr, base);
        }
        catch (std::invalid_argument const &)
        {
            // no code
        }
    }
    return result;
}

std::string
long_to_string (long value, int base)
{
    char temp[32];
    const char * fmt { "%l" };
    if (base == 16)
        fmt = "0x%2lx";
    else if (base == 8)
        fmt = "%#lo";

    (void) snprintf(temp, sizeof temp, fmt, value);
    return std::string(temp);
}

/**
 *  Converts a string to an unsigned long integer.
 *
 * \param s
 *      Provides the string to convert to a signed long integer.
 *
 * \param defalt
 *      The desired default for an empty string. The default \a defalt value
 *      is 0.
 *
 * \param base
 *      If not 0 (the default), this numeric base is used to make the
 *      conversion.
 *
 * \return
 *      Returns the signed long integer value represented by the string.
 *      If the string is empty or has no digits, then the default value is
 *      returned.
 */

unsigned long
string_to_unsigned_long (const std::string & s, unsigned long defalt, int base)
{
    try
    {
        return std::stoul(s, nullptr, base);
    }
    catch (std::invalid_argument const &)
    {
        return defalt;
    }
}

/**
 *  Converts a string to an unsigned integer.
 *
 * \param s
 *      Provides the string to convert to a signed long integer.
 *
 * \param defalt
 *      The desired default for an empty string. The default \a defalt value
 *      is 0.
 *
 * \param base
 *      If not 0 (the default), this numeric base is used to make the
 *      conversion.
 *
 * \return
 *      Returns the signed long integer value represented by the string.
 *      If the string is empty or has no digits, then the default value is
 *      returned.
 */

unsigned
string_to_unsigned (const std::string & s, unsigned defalt, int base)
{
    return unsigned
    (
        string_to_unsigned_long(s, (unsigned long)(defalt), base)
    );
}

/**
 *  Converts a string to an integer.  Simply calls string_to_long().
 *
 * \param s
 *      Provides the string to convert to an integer.
 *
 * \param defalt
 *      The desired default for an empty string. The default \a defalt value
 *      is 0.
 *
 * \param base
 *      If not 0 (the default), this numeric base is used to make the
 *      conversion.
 *
 * \return
 *      Returns the integer value represented by the string.
 */

int
string_to_int (const std::string & s, int defalt, int base)
{
    return int(string_to_long(s, long(defalt), base));
}

std::string
int_to_string (int value, int base)
{
    char temp[32];
    const char * fmt { "%d" };
    if (base == 16)
        fmt = "0x%2x";
    else if (base == 8)
        fmt = "%#o";

    (void) snprintf(temp, sizeof temp, fmt, value);
    return std::string(temp);
}

/**
 *  Tests that a string is not empty and has non-space characters.  Provides
 *  essentially the opposite test that string_is_void() provides.  The
 *  definition of white-space is provided by the std::isspace()
 *  function/macro.
 *
 * \param s
 *      The string pointer to check for emptiness.
 *
 * \return
 *      Returns true if the pointer is valid, the string has a non-zero
 *      length, and is not just white-space.
 */

bool
string_not_void (const std::string & s)
{
   bool result { false };
   if (! s.empty())
   {
      for (int i = 0; i < int(s.length()); ++i)
      {
         if (! std::isspace(s[i]))
         {
            result = true;
            break;
         }
      }
   }
   return result;
}

/**
 *  Tests that a string is empty or has only white-space characters.  Meant to
 *  have essentially the opposite result of string_not_void().  The meaning of
 *  empty is special here, as it refers to a string being useless as a token:
 *
 *      -  The string is of zero length.
 *      -  The string has only white-space characters in it, where the
 *         isspace() macro provides the definition of white-space.
 *
 * \param s
 *      The string pointer to check for emptiness.
 *
 * \return
 *      Returns true if the string has a zero length, or is only
 *      white-space.
 */

bool
string_is_void (const std::string & s)
{
   bool result { s.empty() };
   if (! result)
      result = ! string_not_void(s);

   return result;
}

/**
 *  Compares two strings for a form of semantic equality, for the purposes of
 *  editable_event(), for example.  The strings_match() function returns true
 *  if the comparison items are identical, without case-sensitivity in
 *  character content up to the length of the secondary string.  This allows
 *  abbreviations to match. (And, in scanning routines, the first match is
 *  immediately accepted.)
 *
 * \param target
 *      The primary string in the comparison.  This is the target string, the
 *      one we hope to match.  It is <i> assumed </i> to be non-empty, and the
 *      result is false if it is empty.
 *
 * \param x
 *      The secondary string in the comparison.  It must be no longer than the
 *      target string, or the match is false.
 *
 * \return
 *      Returns true if both strings are are identical in characters, up to
 *      the length of the secondary string, with the case of the characters
 *      being insignificant.  Otherwise, false is returned.
 */

bool
strings_match (const std::string & target, const std::string & x)
{
    bool result { ! target.empty() };
    if (result)
    {
        result = x.length() <= target.length();
        if (result)
        {
            for (int i = 0; i < int(x.length()); ++i)
            {
                if (std::tolower(x[i]) != std::tolower(target[i]))
                {
                    result = false;
                    break;
                }
            }
        }
    }
    return result;
}

/**
 *  Checks for regular expression characters starting at the given
 *  position (which defaults to 0.
 *
 *  The characters are: ". () \ [] {} ^ $ * | ?" }.
 *
 *  One issue is the period, which is used for file extensions and,
 *  in Linux, hidden files. Also some enviroments support other
 *  of these other characters in file-names.
 *
 *  This function creates a temporary std::regex object in order
 *  to validate it.
 *
 * \param s
 *      The string to be searched and validated.
 *
 * \param p
 *      The position at which to start the search. It defaults to
 *      0. If a period is expected, then set p past the period.
 *
 * \return
 *      Returns true if a regex character is found and the regex
 *      does not throw an exception.
 */

bool
string_has_regex (const std::string & s, std::string::size_type p)
{
    static const std::string s_regex_chars { ".()\\[]{}^$*|?" };
    auto rpos { s.find_first_of(s_regex_chars, p) };
    bool result { rpos != std::string::npos };
    if (result)
    {
        try
        {
            std::regex r(s);
        }
        catch (const std::regex_error & e)
        {
            printf("Invalid regex '%s': %s\n", CSTR(s), e.what());

            /*
             * Too many codes to check, for now.
             *
             * if (e.code == std::regex_constants::error_brack)
             *    printf("code error_brack");
             */

            result = false;
        }
    }
    return result;
}

std::string
glob_to_regex (const std::string & globb)
{
    std::string result { "^" };
    for (char c : globb)
    {
        switch (c)
        {
        case '*':   result += ".*";     break;
        case '?':   result += ".";      break;
        case '.':   result += "\\.";    break;
        case '\\':
        case '[': case ']':             /* is this ']' really necessary?    */
        case '(': case ')':
        case '{': case '}':
        case '+': case '^':
        case '$': case '|':

            result += "\\";
            result += c;
            break;

        default:

            result += c;
            break;
        }
    }
    result += "$";
    return result;
}

/**
 *  Checks if the path has a given extension, without using any of
 *  the functions in the filefunctions module.
 *
 * \param path
 *      Provides a presumed file path, which should have an extension,
 *      but might not.
 *
 * \param ext
 *      Provides the target extension of the form ".extchars".
 *      It must provide the period. It must not contain regex-related
 *      characters: "() \ [] {} ^ $ * | ?" }. However, if "*." appears
 *      at the beginning, the "*" is skipped.
 *
 * \return
 *      Returns true only if the path has an extension that matches the
 *      target and contains no regex special characters.
 */

bool
string_ext_match (const std::string & path, const std::string & ext)
{
    auto ppos { path.find_first_of(".") };
    bool result { ppos == std::string::npos && ! ext.empty() };
    if (result)
    {
        bool ext_has_regex { false };   /* we have to ignore ext w/regex    */
        std::string target { ext };     /* make a copy of the ext string    */
        if (target[0] == '*')           /* check for "*." and adapt to it   */
        {
            if (target[0] == '.')
                target = target.substr(1, target.length() - 1);
            else
                ext_has_regex = true;   /* a lone "*" indicates regex here  */
        }
        if (! ext_has_regex)            /* check the rest of the ext target */
        {
            std::string::size_type start { 0 };
            if (target[0] == '.')
                ++start;

            ext_has_regex = string_has_regex(target, start);
        }
        if (ext_has_regex)
        {
            result = false;
        }
        else
        {
            auto len { path.length() - ppos };
            std::string pext { path.substr(ppos, len) };    /* get ".ext"   */
            result = strcasecompare(pext, target);
        }
    }
    return result;
}

/**
 *  Tests if the string parameter contains a match for the given regular
 *  expression.
 *
 * std::regex_search(): Searches for all matches in a string.
 * std::regex_match(): Determine if a whole string matches a pattern.
 *
 * Search Cases:
 *
 *      -   "*.midnam". This a file extension search, flagged by the
 *          target starting with "*." and no regex characters
 *          (e.g. () \ [] {} ^ $ * | ? = but no .) after that.
 *          -   In that case, one could call file_extension_match();
 *              see the filefunctions library.
 *          -   However, we provide the string_ext_match() function,
 *              which is more thorough in checking for regex characters
 *              after the "*.".
 *          -   One more option, by far the best, is to use the
 *              regular expression ".+\.midnam", where ".+" indicates
 *              we want one or more characters before the last period
 *              in the string.
 *      -   "midisong*". Match anything starting with "midisong".
 *      -   "midisong*.mid". Match anything starting with "midisong" and
 *          ending with "mid". Note that "midisong-mid" would match
 *          this expression; use "midisong.*\.mid" instead.
 *      -   "midisong.m*"
 *
 * \param target
 *      Provides a string that needs to be tested as a match.
 *
 * \param pattern
 *      Provides a pattern to check the target against. It should represent
 *      a valid regular expression, but this is not tested.
 *      As a special case (and somewhat iffy case), if the pattern begins
 *      "icase:", then the ignorecase parameter is set to true.
 *
 * \param ignorecase
 *      If true, letter case is ignored in the search.
 *      Might be useful in some cases on Windows.
 */

bool
regex_match
(
    const std::string & rgx,
    const std::string & candidate,
    bool ignorecase
)
{
    bool result { ! rgx.empty() && ! candidate.empty() };
    if (result)
    {
        std::string r { rgx };              /* copy the regular expression  */
        std::string::size_type position { r.find("icase:") };
        if (position == 0)
        {
            position = 6;                   /* the size of "icase:"         */
            r = r.substr(position + 1, r.length() - position + 1);
            ignorecase = true;
        }

        /*
         * Note that std::regex::icase also includes the default grammar
         * option, std::regex::ECMAScript. Also note that the default
         * regex_match() match type is std::regex_constants::match_default.
         */

        std::regex_constants::syntax_option_type grammartype
        {
            ignorecase ? std::regex::icase : std::regex::ECMAScript
        };
        try
        {
            std::regex reggie(r, grammartype);
            result = std::regex_match(candidate, reggie);
        }
        catch (const std::regex_error & e)
        {
            printf("Invalid regex '%s': %s\n", CSTR(r), e.what());

            /*
             * Too many codes to check, for now.
             *
             * if (e.code == std::regex_constants::error_brack)
             *    printf("code error_brack");
             */

            result = false;
        }
    }
    return result;
}

bool
regex_match
(
    const std::string & rgx,
    const std::string & candidate
)
{
    return regex_match(rgx, candidate, false);      /* don't ignore case    */
}

/**
 *  This function is strings_match(), with the added feature that it skips
 *  leading digits and white-space before doing the match.
 */

bool
strings_match_ex (const std::string & target, const std::string & x)
{
    bool result = ! target.empty();
    if (result)
    {
        static const std::string s_skip_set
        {
            "(!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~"   /* ispunct  */
            "0123456789"                            /* digits   */
            " \t\r\n\v\f"                           /* white    */
        };
        std::string::size_type pos = x.find_first_not_of(s_skip_set);
        std::string trimmed_x = x.substr(pos);
        result = ! trimmed_x.empty();
        if (result)
            result = strings_match(target, trimmed_x);
    }
    return result;
}

/**
 *  Returns the source string with all characters converted to lowercase.
 */

std::string
tolower (const std::string & source)
{
    std::string result;
    for (auto c : source)
    {
        char c2 { char(std::tolower(c)) };
        result += c2;
    }
    return result;
}

/**
 *  Returns the source string with all characters converted to uppercase.
 */

std::string
toupper (const std::string & source)
{
    std::string result;
    for (auto c : source)
    {
        char c2 { char(std::toupper(c)) };
        result += c2;
    }
    return result;
}

/**
 *  Easy conversion from boolean to string, "true" or "false".
 */

std::string
bool_to_string (bool x, bool yesno)
{
    if (yesno)
    {
        static const std::string s_yes  { "yes" };
        static const std::string s_no   { "no" };
        return x ? s_yes : s_no ;
    }
    else
    {
        static const std::string s_true  { "true" };
        static const std::string s_false { "false" };
        return x ? s_true : s_false ;
    }
}

/**
 *  Easy conversion from boolean to character, "T" or "F".
 */

char
bool_to_char (bool x)
{
    static char s_true { 'T' };
    static char s_false { 'F' };
    return x ? s_true : s_false ;
}

/**
 *  Converts a pointer to a string.
 */

std::string
pointer_to_string (void * ptr)
{
    char temp[32];
    snprintf(temp, sizeof temp, "0x%p", ptr);
    return std::string(temp);
}

/**
 *  Tokenizes a substanza, defined as the text between square brackets,
 *  including the square brackets.
 *
 *  Other code uses sscanf() to extract data from within "[ ]".  See
 *  midicontrolfile::parse_midi_control_out() for an example.
 *
 * \param tokens
 *      Provides a vector into which to push the tokens.  The destination for
 *      all of the strings found in parsing.
 *
 * \param source
 *      The substanza to be parsed and tokenized.
 *
 * \param bleft
 *      The position in the source at which to start the parsing.  The default
 *      value is 0.
 *
 * \param brackets
 *      Provides the starting and ending characters for the token in a two
 *      character string.  The default is empty, in which case "[]" is
 *      implied.
 *
 * \return
 *      Returns the number of tokens pushed (i.e. the final size of the tokens
 *      vector).  If it returns 0, there are no tokens, and the destination
 *      vector has been cleared.  If it returns 2, then the two tokens are "["
 *      and "]"... the substanza is empty of data.
 */

int
tokenize_stanzas
(
    lib66::tokenization & tokens,
    const std::string & source,
    std::string::size_type bleft,
    const std::string & brackets
)
{
    static std::string s_delims { CFG66_TRIM_CHARS };
    std::string BL { "[" };
    std::string BR { "]" };
    char CBR { ']' };
    if (brackets.size() >= 2)
    {
        BL = brackets[0];
        BR = brackets[1];
        CBR = brackets[1];
    }
    tokens.clear();
    bleft = source.find_first_of(BL, bleft);
    if (bleft != std::string::npos)
    {
        auto bright { source.find_first_of(BR, bleft + 1) };
        if (bright != std::string::npos && bright > bleft)
        {
            tokens.push_back(BL);
            ++bleft;
            if (std::isspace(source[bleft]))
                bleft = source.find_first_not_of(s_delims, bleft);

            if (source[bleft] != CBR)
            {
                for (;;)
                {
                    auto last { source.find_first_of(s_delims, bleft) };
                    if (last == std::string::npos)
                    {
                        if (bright > bleft)
                        {
                            tokens.push_back
                            (
                                source.substr(bleft, bright - bleft)
                            );
                        }
                        break;
                    }
                    else
                    {
                        tokens.push_back(source.substr(bleft, last - bleft));
                        bleft = source.find_first_not_of(s_delims, last);
                    }
                }
            }
            tokens.push_back(BR);
        }
    }
    return int(tokens.size());
}

/**
 *  Tokenizes a string containing a pair of numbers separated by either spaces
 *  or an 'x'.  Useful in grabbing dimensions.  Handles integers or basic
 *  floats.  It assumes only a single delimiter between each token:
 *
 *      -   "1.0x2.0"
 *      -   "1.0 2.0"
 *
 *  No matter what the delimiter, spaces are trimmed from each token.
 *
 *  Compare this function to tokenize_string() in the midi/calculations module
 *  of the Seq66 project.
 *
 * \param source
 *      Provides the string to be parsed into tokens.
 *
 * \param delimiters
 *      The character(s) to use as separators for the tokens. Defaults to a
 *      Space character.
 *
 * \return
 *      Returns the number of tokens converted in a string vector.
 */

lib66::tokenization
tokenize
(
    const std::string & source,
    const std::string & delimiters
)
{
    lib66::tokenization result;
    std::size_t previous { source.find_first_not_of(delimiters) };
    while (previous != std::string::npos)
    {
        std::size_t current { source.find_first_of(delimiters, previous) };
        if (current == std::string::npos)
        {
            std::string temp { trim(source.substr(previous)) };
            result.push_back(temp);
            break;
        }
        else
        {
            std::string temp
            {
                trim(source.substr(previous, current-previous))
            };
            result.push_back(temp);
            previous = source.find_first_not_of(delimiters, current);
        }
    }
    return result;
}

/**
 *  Inserts a tokenpair into the destination map.
 *
 * \param destination
 *      Provides the map into which to insert a tokenpair.
 *
 * \param t
 *      Contains one (and hopefully, two) strings to be made into
 *      the tokenpair.
 *
 * \return
 *      Returns true if the insertion succeeded. The only chance of
 *      failure would be a duplicate t[0].
 */

bool
add_tokenpair
(
    lib66::tokenpairs & destination,
    const lib66::tokenization & t
)
{
    std::string t1 { t[0] };
    std::string t2;
    if (t.size() == 2)
    {
        t2 = t[1];                      /* t2 = strip_quotes(t2) ???        */
    }

    auto p { std::make_pair(t1, t2) };
    auto r { destination.insert(p) };
    return r.second;
}

/**
 *  This function takes a tokenization vector, such as obtained by
 *  obtained by file_read_lines().
 *
 *  Iterates through a vector of "lines", that is, strings that have been
 *  trimmed and had the newlines remove. This makes for an easier
 *  implementation.
 *
 *  An example of such a source string would be one returned by
 *  this function (on Linux): s = file_read_string("/etc/os-release").
 *
 *      PRETTY_NAME="Debian GNU/Linux forky/sid"
 *      NAME="Debian GNU/Linux"
 *      VERSION_CODENAME=forky
 *      ID=debian
 *      HOME_URL="https://www.debian.org/"
 *      SUPPORT_URL="https://www.debian.org/support"
 *      BUG_REPORT_URL="https://bugs.debian.org/"
 *
 * \param source
 *      Provides the string to be parsed into lines, then tokenpairs.
 *
 * \param delimiters
 *      The character(s) separating the tokens. Defaults to a space or
 *      tab character, but the caller likely wants to use an equal-sign.
 *
 * \return
 *      Returns the number of tokens converted in a string vector.
 */

lib66::tokenpairs
tokenize_pairs
(
    const lib66::tokenization & source,
    const std::string & delimiters
)
{
    lib66::tokenpairs result;
    if (! source.empty())
    {
        for (const auto & line : source)
        {
            if (line.empty())
            {
                continue;                           /* break */
            }
            else
            {
                lib66::tokenization t
                {
                    tokenize_quoted(line, delimiters)
                };
                if (! add_tokenpair(result, t))
                    break;
            }
        }
    }
    return result;
}

/**
 *  This function looks up the first string in a toke pair, and, if found
 *  returns the second string.
 *
 * \param storage
 *      The map of "key name : value" pairs to search.
 *
 * \param target
 *      The first string, or "key name" to look up.
 *
 * \return
 *      Returns the second string, or "value". If empty, either the target
 *      was not found, or the "value" really was empty.
 */

std::string
lookup_token_pair
(
    const lib66::tokenpairs & storage,
    const std::string & target
)
{
    std::string result;
    if (auto srch = storage.find(target); srch != storage.end())
        result = srch->second;

    return result;
}

/**
 *  This function makes values in quotes into a single token, and it uses the
 *  space and tab to delimit tokens.
 *
 *  Otherwise it is like tokenize() above.
 *  It handles only double quotes, which should match.  We don't want to watch
 *  out for apostrophes.  The quotes are stripped.
 *
 * \param source
 *      Provides the string to be parsed into tokens.
 *
 * \param delimiters
 *      The character(s) separating the tokens. Defaults to a space or
 *      tab character. This means that, by default, spaces cannot appear
 *      in a quoted string if they are to be removed. Other values, such
 *      as "=" are more appropriate, as long as they do not appear
 *      inside double-quotes.
 *
 * \return
 *     Returns the set of unquoted tokens.
 */

lib66::tokenization
tokenize_quoted
(
    const std::string & source,
    const std::string & delimiters
)
{
    lib66::tokenization result;
    lib66::tokenization temp { tokenize(source, delimiters) };
    if (! temp.empty())
    {
        bool quotes { false };
        std::string quoted;
        for (const auto & token : temp)
        {
            if (token.empty())                      /* wtf? terminates!     */
                break;

            if (token.front() == '"')
            {
                if (token.back() == '"')            /* single-word quote    */
                {
                    if (token.size() > 1)
                    {
                        quoted = token.substr(1, token.length() - 2);
                        if (! quoted.empty())
                            result.push_back(quoted);
                    }
                    else                            /* isolated end quote   */
                        result.push_back(quoted);
                }
                else
                {
                    quotes = true;
                    quoted = token.substr(1);
                }
            }
            else
            {
                if (token.back() == '"')            /* end of quoted string */
                {
                    if (quotes)
                    {
                        quotes = false;
                        quoted += " ";
                        quoted += token.substr(0, token.length() - 1);
                        if (! quoted.empty())
                        {
                            result.push_back(quoted);
                            quoted.clear();         /* in case more quotes  */
                            quotes = false;
                        }
                    }
                }
                else
                {
                    if (quotes)                     /* append the token     */
                    {
                        quoted += " ";
                        quoted += token;
                    }
                    else
                        result.push_back(token);
                }
            }
        }
    }
    return result;
}

/**
 *  Makes a copy of each vector, sorts them, and then checks if they
 *  are identical.
 */

bool
compare_tokenizations
(
    const lib66::tokenization & a,
    const lib66::tokenization & b
)
{
    lib66::tokenization a_sorted { a };
    lib66::tokenization b_sorted { b };
    std::sort(a_sorted.begin(), a_sorted.end());
    std::sort(b_sorted.begin(), b_sorted.end());
    return a_sorted == b_sorted;
}

/**
 *  Simplifies a string by tokenizing it based on spaces, and dropping tokens
 *  that have some special characters and don't start with a letter, then
 *  reassembling the remaining tokens with spaces in between.
 */

std::string
simplify (const std::string & source)
{
    std::string result;
    lib66::tokenization tokens { tokenize(source) };
    if (tokens.empty())
    {
        result = source;
    }
    else
    {
        static std::string s_special { "[:]()" };
        bool first_one { false };
        for (const auto & t : tokens)
        {
            bool ok { bool(std::isalpha(t[0])) };
            if (! ok)
                ok = t.find_first_of(s_special) == std::string::npos;

            if (ok)
            {
                if (first_one)
                    result += " ";

                result += t;
                first_one = true;
            }
        }
    }
    return result;
}

/**
 *  This function looks for a backslash at the *very end* of a string.
 *  If found, it is removed and the line is trimmed at both ends.
 *
 * \param in
 *      Provides the string to be processed.
 *
 * \param [out] out
 *      Provides the destination for the stripped string.
 *
 * \return
 *      Returns true if a continuation character was present.
 */

bool
get_continuation_line (const std::string & in, std::string & out)
{
    bool result { in.back() == '\\' };
    if (result)
    {
        std::string reduced { in.substr(0, in.length() - 1) };
        out = trim(reduced);
    }
    else
    {
        out = trim(in);
    }
    return result;
}

/**
 *  This function creates a vector of lines if the line exceeds the given
 *  width. The line-breaks occur at a white-space boundary.
 *
 * How to do it?
 *
 *  -   Trim the string at both ends for simplicity.
 *  -   Traverse the string until the first white-space less than the width
 *      that is followed by whitespace after the width.
 *  -   Copy all characters up to, but not including, that white-space to
 *      a temporary string.
 *  -   Tack on a backslash.
 *  -   Push the temporary string onto the vector.
 *  -   Move to the next non-white-space and go back to the first step.
 *
 *  This function is meant for a string of relatively short tokens separated
 *  by spaces, i.e. a long line of text of, for example, hex values.
 *  As is often the case with the functions in this module, efficiency is
 *  not considered an issue, as we're dealing with strings from
 *  configuration files and such, and not processing great tomes of
 *  literature.
 *
 * \param in
 *      Provides the string to be processed.
 *
 * \param [out] out
 *      Provides the destination for the continuation lines.
 *
 * \param width
 *      The length before the string gets broken, and the length
 *      each line (ignoring the continuation character). Defaults
 *      to 72.
 *
 * \return
 *      Returns true if the string was long enough to be
 *      continued, and the output vector is needed. Otherwise
 *      there is only one string in the vector, and it will have
 *      a newline appended to it if necessary.
 */

bool
make_continuation_lines
(
    const std::string & in,
    lib66::tokenization & out,
    std::size_t width
)
{
    bool result { in.length() > width };
    out.clear();
    if (result)
    {
        std::string::size_type low_space_pos { in.find_first_of(" ") };
        if (low_space_pos != std::string::npos)
        {
            std::string current_line;
            std::size_t current_total { 0 };
            lib66::tokenization all_tokens { util::tokenize(in) };
            std::size_t down_counter { all_tokens.size() };
            for (const auto & t : all_tokens)
            {
                /* We need to output the last token with a newline
                 * (if not already present)
                 */

                if (--down_counter == 0)
                {
                    current_line += t;
                    if (t.back() != '\n')
                        current_line += "\n";

                    out.push_back(current_line);
                }
                else
                {
                    current_total += t.length() + 1;    /* token plus space */
                    if (current_total < width)
                    {
                        current_line += t + " ";
                    }
                    else
                    {
                        current_line += "\\\n";         /* add a newline    */
                        out.push_back(current_line);
                        current_line = t + " ";
                        current_total = t.length() + 1;
                    }
                }
            }

            /*
             * Strike the ending " \\" from the last line.
             *
             * std::string & last_line { out.back() };
             * last_line = last_line.substr(0, last_line.length() - 2);
             */
        }
        else
            result = false;
    }
    if (! result)
    {
        std::string tmp { in };
        if (in.back() != '\n')
            tmp += "\n";

        out.push_back(tmp);
    }
    return result;
}

/**
 *
 *  This is a simplistic string-conversion function; it requires that
 *  the source string be ASCII-encoded.
 *
 * Windows:
 *
 *  -#  Handle the trivial case of an empty string.
 *  -#  Determine the required length of the new string.
 *  -#  Construct a new string of required length.
 *  -#  Convert the old string to the new string.
 *
 * Linux:
 *
 *  Just do a simple assign.
 *
 */

std::wstring
widen_string (const std::string & source)
{
    if (source.empty())
        return std::wstring();          /* trivial case of empty string     */

#if defined PLATFORM_WINDOWS
    std::size_t required_length
    {
        ::MultiByteToWideChar
        (
            CP_UTF8, 0, CSTR(source), int(source.length()), 0, 0
        )
    };
    std::wstring result(required_length, L'\0');
    ::MultiByteToWideChar
    (
        CP_UTF8, 0, CSTR(source), int(source.length()),
        &result[0], int(result.length())
    );
    return result;
#else
    std::wstring result;
    result.assign(source.begin(), source.end());
    return result;
#endif
}

/**
 *  Takes a string and adds line breaks to make it fit full words within
 *  a margin. Any existing line breaks are treated like spaces.
 *
 *  This function can optionally add a comment character at the beginning
 *  of each line, followed by a space.
 *
 *  As with most of our string functions, this one isn't built for speed or
 *  space-saving.
 *
 * Method:
 *
 *  -#  Tokenize the string using CFG66_WHITE_CHARS = " \t\r\n\v\f" as
 *      the delimiters.
 *
 * \param source
 *      Provides the string to be wrapped.
 *
 * \param margin
 *      Provides the wrap margin, beyond which no character will appear.
 *      Words that hit that limit are belayed to the next line. The default
 *      margin is 80.
 *
 * \param commentchar
 *      If non-zero (which is the default), then this character plus a
 *      space is prepended to each line.  A common value is "#", so that
 *      "# " is prepended..
 *
 * \return
 *      Returns the word-wrapped string.
 */

std::string
word_wrap (const std::string & source, std::size_t margin, char commentchar)
{
    std::string result;
    if (! source.empty())
    {
        std::string commenting { "  " };
        std::size_t linelen { 0 };
        lib66::tokenization words { tokenize(source, CFG66_WHITE_CHARS) };
        commenting[0] = commentchar;
        for (auto w : words)
        {
            bool room { (linelen + w.length()) < margin };
            if (linelen == 0 || ! room)
            {
                if (commentchar != 0)
                    w = commenting + w;

                if (! room)
                    result += "\n";

                result += w;
                linelen = w.length();
            }
            else
            {
                w = " " + w;
                result += w;
                linelen += w.length();
            }
        }
        if (linelen > 0)
            result += "\n";
    }
    return result;
}

/**
 *  This function is meant for --help. It allows the display of long
 *  help text for an option by splitting the description line and indenting
 *  any subsequent lines that are necessary.
 *
 *  As an example, consider this line from another application:
 *
 *  -U, --jack-session uuid  Set UUID for JACK session; turns on session
 *                           management. Use 'on' to enable it and let JACK
 *                           set the UUID.
 *
 * \param source
 *      Provides a string defining a command-line option (for example). In
 *      the example above, this is the text at the right.
 *
 * \param leftmargin
 *      Provides the margin for lines after the first (if necessary).
 *      This provides the hanging indent.
 *
 * \param rightmargin
 *      Provides the maximum length of the lines that are generated.
 *
 * \return
 *      Returns the reformatted string.
 */

std::string
hanging_word_wrap
(
    const std::string & source,
    std::size_t leftmargin,
    std::size_t rightmargin
)
{
    std::string result;
    if (! source.empty())
    {
        /*
         * int line = 0;                       // the first line   //
         */

        std::size_t linelen { leftmargin };
        std::string padding(leftmargin, ' ');
        lib66::tokenization words { tokenize(source, CFG66_WHITE_CHARS) };
        for (auto w : words)
        {
            bool room { (linelen + w.length()) < rightmargin };
            if (! room)
            {
                result += "\n";
                if (leftmargin > 0)
                    result += padding;

                linelen = leftmargin;

                /*
                 * ++line;
                 */
            }
            w = " " + w;
            result += w;
            linelen += w.length();
        }
    }
    return result;
}

/**
 *  Converts a tokenization to a (probably long) string.
 *
 * \param tokens
 *      A vector of strings.
 *
 * \param separators
 *      The character(s) to output after each token. The default is
 *      an empty string, which means no separators are used. Useful
 *      separators are " " or "\n". The latter is not needed if
 *      the vector's strings already have one.
 *
 * \return
 *      Returns the single concatenated string. Empty if tokens was
 *      empty.
 */

std::string
tokenization_to_string
(
    const lib66::tokenization & tokens,
    const std::string &  separators
)
{
    std::string result;
    for (auto & t : tokens)
    {
        result += t;
        if (! separators.empty())
            result += separators;
    }
    return result;
}

/**
 *  Converts a number represented by a C hex value (e.g. "0x10") to
 *  the corresponding string in decimal format.
 *
 *  Note that an unsigned value is used as the intermediate result,
 *  rather than using unsigned long. At least for now.
 *
 * \param hexstr
 *      The number expressed in C/C++'s hex notation ("0x10"). Note that
 *      this also works with octal notation ("020").
 *
 * \return
 *      Returns the string in decimal format.
 */

std::string
hex_to_unsigned_decimal (const std::string & hexstr)
{
    unsigned value { string_to_unsigned(hexstr) };
    return std::to_string(value);
}

/**
 *  Sort of the inverse of hex_to_unsigned_decimal(), but it can
 *  deal with signed decimal as well.
 */

std::string
decimal_to_hex (const std::string & decstr)
{
    std::string result;
    try
    {
        int value { std::stoi(decstr, nullptr, 10) };
        const char * fmt { value < 256 ? "0x%02X" : "0x%X" };
        char tmp [32];
        (void) snprintf(tmp, sizeof tmp, fmt, value);
        result = tmp;
    }
    catch (std::invalid_argument const &)
    {
        result = "invalid decimal argument";
    }
    catch (std::out_of_range const &)
    {
        result = "out of int range";
    }
    return result;
}

/**
 *  Slightly similar to word_wrap(), but newlines are preserved, and
 *  no formatting is done apart from prepending the comment character
 *  to each line.
 */

std::string
line_comments (const std::string & source, char commentchar)
{
    std::string result;
    if (! source.empty())
    {
        std::string commenting;
        std::string::size_type nlpos;
        std::string::size_type start { 0 };
        if (commentchar != 0)
        {
            commenting = "  ";
            commenting[0] = commentchar;
        }
        do
        {
            nlpos = source.find_first_of("\n", start);

            std::size_t count
            {
                nlpos != std::string::npos ?
                    nlpos - start + 1 : std::string::npos
            };
            std::string line { source.substr(start, count) };
            if (! target_terminated(line))
                line += "\n";

            if (! commenting.empty())
                result += commenting;

            result += line;
            start += line.length();
            if (nlpos == std::string::npos)
                result += "\n";
        }
        while (nlpos != std::string::npos);
    }
    return result;
}

/**
 *  Extract the first sentence (of a long description). If there is no ender
 *  character, then the whold string is used. If longer than the limit, then
 *  that amount is used, with "..." appended.
 *
 * \param source
 *      The source string, which might be a short string, a sentence, or a
 *      whole paragraph.
 *
 * \param limit
 *      The maximum number of characters to extract from the source.
 *      Defaults to 72.
 *
 * \param ender
 *      The character that ends the sentence. Defaults to a period.
 */

std::string
first_sentence
(
    const std::string & source,
    std::size_t limit, char ender
)
{
    std::string result;
    auto pos { source.find(ender) };
    bool addellipse { false };
    if (pos != std::string::npos)
    {
        if (pos >= limit)
        {
            pos = limit - 3;
            addellipse = true;
        }
    }
    else
    {
        pos = limit - 1;
        addellipse = source.length() > pos;
    }
    result = source.substr(0, pos + 1);
    if (addellipse)
        result += "...";

    return result;
}

/**
 *  This function is similar to, but more general than, the
 *  shorten_file_spec() in the filefunctions module.
 *
 *  Shortens a string, to make sure it is no longer than the
 *  provided length value, by removing character in the middle,
 *  if necessary, and replacing them with an ellipse.
 *
 * \param source
 *      The file specification, including the full path to the file, and the
 *      name of the file.
 *
 * \param leng
 *      Provides the length to which to limit the string. Defaults
 *      to 72, adequate for displaying a long line in our normal-width
 *      command-line window.
 *
 * \return
 *      Returns the source parameter, possibly shortened to fit within the
 *      desired length.
 */

std::string
shorten_long_string (const std::string & source, int leng)
{
    std::string result;
    std::size_t sz { source.size() };
    if (sz > std::size_t(leng))
    {
        std::string ellipse { "..." };
        std::size_t halflength
        {
            (std::size_t(leng) - ellipse.size()) / 2 - 1
        };
        std::string lastpart { source.substr(sz - halflength - 1) };
        result = source.substr(0, halflength);
        result += ellipse + lastpart;
    }
    else
        result = source;

    return result;
}

/**
 *  Simply counts the number of a specific character (newline by default)
 *  in the string. Returns -1 upon error, an empty string.
 */

int
count_character (const std::string & s, char target)
{
    int result { s.empty() ? (-1) : 0 };
    if (result == 0)
    {
        std::string::size_type nlpos { 0 };
        for (;;)
        {
            nlpos = s.find_first_of(target, nlpos);
            if (nlpos != std::string::npos)
            {
                ++nlpos;
                ++result;
            }
            else
                break;
        }
    }
    return result;
}

/**
 *  Does nothing but determine if the final character matches the target.
 *  By default the target is a newline.
 */

bool
target_terminated (const std::string & s, char target)
{
    bool result { false };
    if (! s.empty())
        result = s.back() == target;

    return result;
}

/*--------------------------------------------------------------------------
 * Functions that support nsm66. From NSM's file module.
 *--------------------------------------------------------------------------*/

/**
 *  This function calculates a djb2 hash modulo 65521.
 */

std::string
simple_hash (const std::string & s)
{
    unsigned long hash { 5381 };
    for (auto ch : s)
        hash = ((hash << 5) + hash) + ch;

    hash %= 65521;
    return std::to_string(hash);
}

}           // namespace util

/*
 * strfunctions.cpp
 *
 * vim: sw=4 ts=4 wm=4 et ft=cpp
 */
