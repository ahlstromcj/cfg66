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
 * \file          filefunctions.cpp
 *
 *    Provides the implementations for safe replacements for the various C
 *    file functions.
 *
 * \library       cfg66
 * \author        Chris Ahlstrom
 * \date          2015-11-20
 * \updates       2026-11-29
 * \version       $Revision$
 *
 *    We basically include only the functions we need for Seq66, not
 *    much more than that.  These functions are adapted from our xpc_basic
 *    project.
 *
 *    In addition, internally we want to handle all file-specifications in
 *    UNIX format, even if the name includes Window's constructs such as "C:".
 *    So the normalize_path() function (which converts both ways) is used
 *    heavily.  For OS calls, we want to use the native format.
 *
 *    Note that, while some functions use the C++17 std::filesystem
 *    construct, many are still basically C code. (The same is true of
 *    the ftswalker module).
 */

#include <algorithm>                    /* std::replace() function          */
#include <cstdlib>                      /* realpath()/_fullpath()/getenv()  */
#include <cstring>                      /* std::strlen(), strerror_r() etc. */
#include <ctime>                        /* std::strftime()                  */
#include <filesystem>                   /* std::filesystem::path            */
#include <limits>                       /* std::numeric_limits<>::max()     */
#include <regex>                        /* std::regex, smatch, etc.         */
#include <sys/stat.h>

#include "cfg66-config.h"               /* HAVE macros defined by meson     */
#include "c_macros.h"                   /* not_nullptr() macro, etc.        */
#include "platform_macros.h"            /* operating system/compiler macros */
#include "util/msgfunctions.hpp"        /* info/error message functions     */
#include "util/filefunctions.hpp"       /* free functions in util n'space   */
#include "util/strfunctions.hpp"        /* free functions in util n'space   */

#if ! defined PLATFORM_WINDOWS
#include <glob.h>                       /* ::glob() to get wildcards        */
#endif

/**
 *  Kludge for realpath() not readily available in MSYS2, because it is a
 *  GNU extension. In this case we use the home-grown function in the
 *  util/realpath.c module.
 */

#if defined PLATFORM_CYGWIN

EXTERN_C_DEC
extern char * realpath_cyg (const char * path, char got_path []);
EXTERN_C_END

#endif

/*
 *  More legacy configuration macros.
 *
 * #if defined PLATFORM_UNIX?
 */

#if HAVE_LIMITS_H
#include <limits.h>                     /* PATH_MAX                         */
#elif HAVE_LINUX_LIMITS_H
#include <linux/limits.h>               /* PATH_MAX                         */
#endif

#if defined PLATFORM_GLIBC              /* TO DO!!!!                        */
#include <sys/auxv.h>                   /* getauxvalue() glibc function     */
#endif

#if defined PLATFORM_WINDOWS            /* Microsoft platform               */

#include <dir.h>                        /* file-name info and getcwd()      */
#include <fcntl.h>                      /* open(2), O_RDWR, O_CREAT         */
#include <io.h>                         /* _access_s()                      */
#include <share.h>                      /* _SH_DENYNO                       */

#if defined PLATFORM_MSVC               /* Microsoft compiler vs MingW      */
#define F_OK        0x00                /* existence                        */
#define X_OK        0x01                /* executable, not useful w/Windows */
#define W_OK        0x02                /* writability                      */
#define R_OK        0x04                /* readability                      */

#define S_ACCESS    _access_s           /* Microsoft's safe access()        */
#define S_CHDIR     _chdir              /* Microsoft's chdir()              */
#define S_CLOSE     _close              /* Microsoft's close()              */
#define S_FOPEN     fopen_s             /* Microsoft's safe fopen()         */
#define S_GETCWD    _getcwd             /* Microsoft's getcwd()             */
#define S_LSEEK     _lseek              /* Microsoft's lseek()              */
#define S_MKDIR     _mkdir              /* Microsoft's mkdir()              */
#define S_OPEN      _sopen_s            /* Microsoft's safe open()          */
#define S_RMDIR     _rmdir              /* Microsoft's rmdir()              */
#define S_FCHMOD    _fchmod             /* Microsoft's fchmod function ?    */
#define S_FSTAT     _fstat              /* Microsoft's fstat function ?     */
#define S_STAT      _stat               /* Microsoft's stat function        */
#define S_UNLINK    _unlink             /* Microsoft file deletion function */
#define S_MAX_FNAME _MAX_FNAME          /* Microsoft's filename size (260!) */
#define S_MAX_PATH  _MAX_PATH           /* Microsoft's path size (260!)     */

using stat_t = struct _stat;

#else                                   /* not PLATFORM_MSVC: Mingw         */

#define S_ACCESS    _access_s           /* Microsoft's safe access()        */
#define S_CHDIR     chdir
#define S_CLOSE     _close              /* Microsoft's close()              */
#define S_FOPEN     fopen_s             /* Microsoft's safe fopen()         */
#define S_GETCWD    _getcwd             /* Microsoft's getcwd()             */
#define S_LSEEK     _lseek              /* Microsoft's lseek()              */
#define S_MKDIR     mkdir
#define S_OPEN      _sopen_s            /* Microsoft's safe open()          */
#define S_RMDIR     rmdir
#define S_FCHMOD    _chmod              /* Microsoft's fchmod function ?    */
#define S_FSTAT     fstat
#define S_STAT      stat
#define S_UNLINK    _unlink             /* Microsoft file deletion function */
#define S_MAX_FNAME _MAX_FNAME          /* Microsoft's filename size (260!) */
#define S_MAX_PATH  _MAX_PATH           /* Microsoft's path size (260!)     */

using stat_t = struct stat;

#endif                                  /* PLATFORM_MSVC                    */

#else                                   /* non-Microsoft stuff follows      */

#include <fcntl.h>                      /* open(2), O_RDWR, O_CREAT         */
#include <unistd.h>                     /* stuff like geteuid()             */

#define S_ACCESS    access              /* ISO/POSIX/BSD unsafe access()    */
#define S_CHDIR     chdir               /* ISO/POSIX/BSD chdir()            */
#define S_CLOSE     close               /* ISO/POSIX/BSD close()            */
#define S_FOPEN     fopen               /* ISO/POSIX/BSD safe sprintf()     */
#define S_GETCWD    getcwd              /* ISO/POSIX/BSD getcwd()           */
#define S_LSEEK     lseek               /* ISO/POSIX/BSD lseek()            */
#define S_MKDIR     mkdir               /* ISO/POSIX/BSD mkdir()            */
#define S_OPEN      open                /* ISO/POSIX/BSD safe open()        */
#define S_RMDIR     rmdir               /* ISO/POSIX/BSD rmdir()            */
#define S_FCHMOD    fchmod              /* ISO/POSIX/BSD fchmod function    */
#define S_FSTAT     fstat               /* ISO/POSIX/BSD fstat function     */
#define S_STAT      stat                /* ISO/POSIX/BSD stat function      */
#define S_UNLINK    unlink              /* ISO etc. file deletion function  */
#define S_MAX_FNAME NAME_MAX            /* ISO/POSIX/BSD stat function      */
#define S_MAX_PATH  PATH_MAX            /* POSIX path size                  */

using stat_t = struct stat;

#endif                                  /* PLATFORM_WINDOWS                 */

/**
 *  A macro for the error code when a file does not exist.
 */

#define ERRNO_FILE_DOESNT_EXIST     2   /* true in Windows and Linux        */

/**
 *  A more comprehensible name for the type of errno.
 */

using errno_t = int;

namespace util
{

/**
 *  All file-specifications internal to Seq66 and in its configuration files
 *  use the UNIX path separator ("/"), no matter what the operating system.
 *  Also, select the HOME or LOCALAPPDATA environment variables depending on
 *  whether building for Windows or not.  LOCALAPPDATA points to the root of
 *  the Windows user's configuration directory, AppData/Local.
 *
 *      APPDATA         C:\Users\username\AppData\Roaming
 *      LOCALAPPDATA    C:\Users\username\AppData\Local
 *      HOMEDRIVE       C:
 *      HOMEPATH        \Users\username
 */

#if defined PLATFORM_WINDOWS
static const std::string s_path_slash       { "\\" };
static const char        s_path_slash_char  { '\\' };
static const std::string s_env_homedrive    { "HOMEDRIVE" };
static const std::string s_env_homepath     { "HOMEPATH" };
static const std::string s_env_config       { "LOCALAPPDATA" };
static const std::string sm_sp_separator    { ";" };
#else
static const std::string s_path_slash       { "/" };
static const char        s_path_slash_char  { '/' };
static const std::string s_env_home         { "HOME" };
static const std::string s_env_config       { ".config" }; /* not an env var */
static const std::string sm_sp_separator    { ":" };
#endif

static const std::string s_path_slashes     { "/\\" };

/*
 *  An accessor for the OS-dependent path separators.
 *
 *  Also see the user_home() and user_config() functions further below.
 */

/**
 *  Returns the OS-dependent slash string.
 */

const std::string &
path_slash ()
{
    return s_path_slash;
}

/**
 *  Returns the UNIX path separator, no matter the build platform.
 *  See os_path_slash() below.
 */

char
unix_path_slash ()
{
    return '/';
}

/**
 *  Returns the default path separator. Based on the operating system:  a
 *  backslash for Windows and (laughing) CPM and DOS, and a forward slash
 *  for UNIXen.
 */

char
os_path_slash ()
{
    return s_path_slash_char;
}

const std::string &
path_env_separator ()
{
    return sm_sp_separator;
}

/*
 *  Almost equivalent to PLATFORM_WINDOWS.
 */

#if defined PLATFORM_MING_OR_WINDOWS

/**
 *  An internal function to assist other copying functions.  All parameters
 *  are assumed to have been guaranteed valid by the caller.
 *
 * \param destination
 *      The pointer to the area to receive the copy.
 *
 * \param destsize
 *      The maximum number of characters to be copied, plus one.  The space
 *      needed for the terminating null character must be included in this
 *      count.
 *
 * \param source
 *      The null-terminated string to be copied.
 *
 * \param sourcelimit
 *      An optional number of characters to which to limit the source string.
 *      It defaults to 0.  The caller does not need to guarantee that it is
 *      not longer than the actual length of the source; the copying stops at
 *      the null character.
 *
 *      -   If 0, the limit is set to the length of the source.
 *      -   If greater than the actual length of the source, the limit is set
 *          to the length of the source.
 *
 * \return
 *      Returns 'true' if the parameters were valid, so that the whole source
 *      string could be copied (without truncation).  Even if the parameters
 *      were invalid, the destination still can be used safely -- it might be
 *      empty or truncated, though.
 */

static bool
s_stringcopy
(
   char * destination,
   size_t destsize,
   const char * source,
   size_t sourcelimit = 0
)
{
    bool result { false };
    size_t length { std::strlen(source) };      /* inefficient              */
    *destination = 0;                           /* empty out destination    */
    if (sourcelimit > length || sourcelimit == 0)
        sourcelimit = length;

    if (sourcelimit <= std::numeric_limits<std::size_t>::max()) /* sanity   */
    {
        /*
         * This code checks the length of the source string, and decides
         * if it can copy the whole string, or has to limit the string and
         * enforce the null terminator.
         */

#if defined PLATFORM_MSVC

        int rcode;
        size_t count { _TRUNCATE };              /* overloaded parameter!!  */
        if (sourcelimit < destsize)              /* truncation impossible   */
        {
            destsize = sourcelimit + 1;
            count = sourcelimit;
        }
        rcode = strncpy_s                        /* guaranteed null byte    */
        (
            destination, destsize, source, count
        );
        if (rcode == 0)
            result = true;
        else
            util::warn_message("stringcopy truncation");
#else
        if (sourcelimit < destsize)              /* truncation impossible   */
        {
            destsize = sourcelimit + 1;
            result = true;
        }
        else                                     /* truncation definite     */
            util::warn_message("stringcopy truncation");

        (void) std::strncpy(destination, source, destsize);
        destination[destsize-1] = 0;
#endif
    }
    return result;
}

#endif  // defined PLATFORM_MING_OR_WINDOWS

/**
 *  A static function to make safer copies of a system error message than does
 *  strerror().  Replaces strerror() [Borland], strerror_s() [Microsoft], and
 *  strerror_r() [GNU].  The differences in the three functions are accounted
 *  for in this implementation.
 *
 * \win32
 *    The Windows version returns a 0 (success) when the errnum value is such
 *    that it yields an "Unknown error"!  In Microsoft's crtdefs.h, errno_t is
 *    an integer.  The values in Microsoft's errno.h go up to only a couple
 *    hundred.  Nobody defines an ELAST value, so we will here, for now.
 *
 * \param errnum
 *      The errno variable to be translated to a message.
 *
 * \return
 *      Returns an empty string if no error occurred in the function.
 */

static std::string
string_errno (errno_t errnum)
{
    std::string result;
    char dest [1024];                   /* static allocation for now only   */
    bool ok { true };                   /* start optimistically             */
    dest[0] = 0;                        /* make it an empty string to start */

#if defined PLATFORM_MING_OR_WINDOWS
#define ELAST (EWOULDBLOCK + 1)         /* Can change at vendor whim!       */

    if (errnum != 0)
    {
        int rcode { strerror_s(dest, sizeof dest, errnum) };
        ok = (errnum >= 0) && (errnum < ELAST) ? (rcode == 0) : false ;
    }
    else
        ok = s_stringcopy(dest, sizeof dest, "Possible truncation");

#endif

#if defined PLATFORM_XSI

    int rcode { strerror_r(int(errnum), dest, sizeof dest) };
    ok = rcode == 0;

#elif defined PLATFORM_GNU

    /*
     * This code gets compiled in Qt/Mingw on Windows.
     */

    char * msg { strerror(int(errnum)) };
    (void) strncpy(dest, msg, sizeof dest - 1);

#else

    const char * msg { strerror(errnum) };
    (void) std::strncpy(dest, msg, sizeof dest - 1);

#endif

    if (ok)
        result = std::string(dest);
    else
        result = std::string("string_errno() internal error");

    return result;
}

/**
 *  Checks for a file error, reporting it to the error-log if there is one.
 *
 * \private
 *      This function is visible and used only in this module, and assumes
 *      that the pointer parameters have been checked by the caller.
 *
 * \param filename
 *      Provides the name of the file to be handled.
 *
 * \param mode
 *      Provides the mode of usage for the file, which can be one of the
 *      file-opening mode, or the number of the function in which the failure
 *      occurred.
 *
 * \param errnum
 *      Provides the error code.  If 0, there is no error to report.
 *
 * \return
 *      Returns the status of the \a errnum variable.
 */

static bool
s_file_error
(
    const std::string & filename,
    const std::string & mode,
    int errnum
)
{
    bool result { errnum == 0 };
    if (! result)
    {
        std::string temp { string_errno(errnum) };
        temp += " (mode/function " + mode + ")";
        file_error(temp, filename);
    }
    return result;
}

/**
 *  Checks a file for the desired access modes.  The following modes are
 *  defined, and can be OR'd:
 *
\verbatim
      POSIX Value Windows  Meaning
      F_OK    0   0x00     Existence
      X_OK    1   N/A      Executable
      W_OK    2   0x04     Writable
      R_OK    4   0x02     Readable
\endverbatim
 *
 * \win32
 *      Windows does not provide a mode to check for executability.
 *
 * \param filename
 *      Provides the name of the file to be checked.
 *
 * \param mode
 *      Provides the mode of the file to check for.  This value should be in
 *      the cross-platform set of file-mode's for the various versions of the
 *      fopen() function.
 *
 * \return
 *      Returns 'true' if the requested modes are all supported for the file.
 */

bool
file_access (const std::string & filename, int mode)
{
    bool result { file_name_good(filename) };
    if (result)
    {
#if defined PLATFORM_MSVC
       /**
        * Passing in X_OK here on Windows 7 yields a debug assertion!  For
        * now, we just have to return false if that value is part of the mode
        * mask.
        */

        if (mode & X_OK)
        {
            errprint("cannot test X_OK (executable bit) on Windows");
            result = false;
        }
        else
        {
            int errnum { S_ACCESS(CSTR(filename), mode) };
            result = errnum == 0;
        }
#else
        int errnum { S_ACCESS(CSTR(filename), mode) };
        result = errnum == 0;
#endif
    }
    return result;
}

/**
 *    Checks a file for existence.
 *
 * \param filename
 *    Provides the name of the file to be checked.
 *
 * \return
 *    Returns 'true' if the file exists.
 *
 */

bool
file_exists (const std::string & filename)
{
    return file_access(filename, F_OK);
}

/**
 *  Kind of a generic check. Used in NSM's jackpatch.
 */

bool
file_status (const std::string & filename)
{
    stat_t statusbuf;
    int statresult { S_STAT(CSTR(filename), &statusbuf) };
    return statresult == 0;
}

/**
 *    Checks a file for readability.
 *
 * \param filename
 *    Provides the name of the file to be checked.
 *
 * \return
 *    Returns 'true' if the file is readable.
 *
 */

bool
file_readable (const std::string & filename)
{
    return file_access(filename, R_OK);
}

/**
 *    Checks a file for writability.
 *
 * \param filename
 *    Provides the name of the file to be checked.
 *
 * \return
 *    Returns 'true' if the file is writable.
 *
 */

bool
file_writable (const std::string & filename)
{
    return file_access(filename, W_OK);
}

/**
 *    Checks a file for readability and writability.  An even stronger test
 *    than file_exists.  At present, we see no need to distinguish read and
 *    write permissions.  We assume the file is fully accessible only if the
 *    file has both permissions.
 *
 *    This can be surprising if one wants only to read a file, and the file is
 *    read-only.
 *
 * \param filename
 *    Provides the name of the file to be checked.
 *
 * \return
 *    Returns 'true' if the file is readable and writable.
 */

bool
file_read_writable (const std::string & filename)
{
    return file_access(filename, R_OK|W_OK);
}

/**
 *    Checks a file for the ability to be executed.
 *
 * \param filename
 *    Provides the name of the file to be checked.
 *
 * \return
 *    Returns 'true' if the file exists.
 */

bool
file_executable (const std::string & filename)
{
    bool result { file_name_good(filename) };
    if (result)
    {
        stat_t statusbuf;
        int statresult { S_STAT(CSTR(filename), &statusbuf) };
        if (statresult == 0)                          /* a good file handle? */
        {
#if defined PLATFORM_MSVC
            result = (statusbuf.st_mode & _S_IEXEC) != 0;
#else
            result =
            (
                ((statusbuf.st_mode & S_IXUSR) != 0) ||
                ((statusbuf.st_mode & S_IXGRP) != 0) ||
                ((statusbuf.st_mode & S_IXOTH) != 0)
            );
#endif
        }
        else
            result = false;
    }
    return result;
}

/**
 *    Checks a file to see if it is a directory.  This function is also used
 *    in the function of the same name in fileutilities.cpp.
 *
 * \param filename
 *    Provides the name of the directory to be checked.
 *
 * \return
 *    Returns 'true' if the file is a directory.
 */

bool
file_is_directory (const std::string & filename)
{
    bool result { file_name_good(filename) };
    if (result)
    {
        stat_t statusbuf;
        int statresult { S_STAT(CSTR(filename), &statusbuf) };
        if (statresult == 0)                           // a good file handle?
        {
#if defined PLATFORM_MSVC
            result = (statusbuf.st_mode & _S_IFDIR) != 0;
#else
            result = (statusbuf.st_mode & S_IFDIR) != 0;
#endif
        }
        else
            result = false;
    }
    return result;
}

/**
 *  Determines the size of a file. An alternative, but apparently less
 *  reliable method is the following, which apparently needs to be put in a
 *  try-catch block.
 *
 *  std::ifstream file(m_name, std::ios::in | std::ios::binary | std::ios::ate);
 *  bool result = file.is_open();
 *  (void) file.seekg(0, file.end);     // seek to the file's end
 *  m_file_size = file.tellg();         // get the end offset
 *
 *  Another option is to #include <filesystem> and call
 *  std::uintmax_t file_size (const std::filesystem::path& p), which
 *  throws (but there is a noexcept version as well).
 *
 * \param filename
 *      The name of the file. If it is a directory, this function will fail.
 *
 * \return
 *      Returns the size of the file or 0 if the file is of size 0 or is
 *      not a file.
 */

size_t
file_size (const std::string & filename)
{
    size_t result { 0 };
    if (file_name_good(filename))
    {
        stat_t statusbuf;
        int statresult { S_STAT(CSTR(filename), &statusbuf) };
        if (statresult == 0)                           // a good file handle?
            result = statusbuf.st_size;
    }
    return result;
}

/**
 *  Verifies that a file-name pointer is legal.  The following checks are
 *  made:
 *
 *          -  The file-name is not empty.
 *          -  The file-name is not one of the following:
 *              -  "stdout"
 *              -  "stdin"
 *              -  "stderr"
 *
 *  Does not replace any function, but is a helper function that is worthwhile
 *  to expose publicly.
 *
 * \param fname
 *    Provides the file name to be verified.
 *
 * \return
 *    Returns 'true' if the file-name is valid.
 */

bool
file_name_good (const std::string & fname)
{
    bool result { ! fname.empty() };
    if (result)
    {
        result = fname != "stdout" && fname != "stdin" && fname != "stderr";
        if (! result)
            file_message("file-name invalid", fname);
    }
    return result;
}

/**
 *  Verifies that a file-mode pointer is legal.  The following checks of the
 *  file-mode string are made:
 *
 *       -  The mode is not empty.
 *       -  The mode is one of the following:
 *          -  r, w, a
 *          -  r+, w+, a+
 *          -  rb, wb, ab
 *          -  rb+, wb+, ab+
 *          -  r+b, w+b, a+b
 *          -  rt, wt, at
 *          -  rt+, wt+, at+
 *          -  r+t, w+t, a+t
 *          In other words, non-standard extensions are not allowed.
 *
 *  Does not replace any function, but is a helper function that is worthwhile
 *  to expose publicly.
 *
 * \param mode
 *      Provides the file-opening mode string to be verified.
 *
 * \return
 *      Returns 'true' if the file-name is valid.
 *
 */

bool
file_mode_good (const std::string & mode)
{
    bool result { ! mode.empty() };
    if (result)
    {
        /*
         * Accept only valid characters here.  Note that this test will
         * reject empty strings as well.
         */

        result = mode[0] == 'r' || mode[0] == 'w' || mode[0] == 'a';
        if (result)
        {
            if (mode[1] != 0)
            {
                result = mode[1] == '+' || mode[1] == 'b' || mode[1] == 't';
                if (result)
                {
                    if (mode[2] != 0)
                    {
                        result = mode[2] == '+' || mode[2] == 'b' ||
                            mode[2] == 't';

                        if (result)
                            result = mode[3] == 0;
                    }
                }
            }
        }
        if (! result)
            file_message("file-mode invalid", mode);
    }
    return result;
}

/**
 *  Opens a file in the desired operating mode.  It replaces fopen() or
 *  fopen_s() [Microsoft].
 *
 * \note
 *      Both the Microsoft and GNU "fopen" functions provide an errno-style
 *      error code when the function fails.  The Microsoft function fopen_s()
 *      returns the error-code directly.  The fopen(3) function returns a null
 *      pointer, and sets the value of 'errno' to indicate the error.
 *
 * \param filename
 *      Provides the name of the file to be opened.
 *
 * \param mode
 *      Provides the mode of the file.  See the file_mode_good() function.
 *      This value should be in the cross-platform set of file-mode's for the
 *      various versions of the fopen() function.
 *
 * \return
 *      Returns the file pointer if the function succeeded.  Otherwise, a null
 *      pointer is returned.  The caller must check this value before
 *      proceeding to use the file-handle.
 */

std::FILE *
file_open (const std::string & filename, const std::string & mode)
{
    std::FILE * filehandle { nullptr };
    if (file_name_good(filename) && ! mode.empty())
    {
#if defined PLATFORM_WINDOWS      /* MSVC undefined in Qt on Windows  */
        int errnum { (int) S_FOPEN(&filehandle, CSTR(filename), CSTR(mode)) };
        if (errnum != 0)
            filehandle = nullptr;
#else
        int errnum { 0 };
        filehandle = S_FOPEN(CSTR(filename), CSTR(mode));
        if (is_nullptr(filehandle))
            errnum = errno;
#endif

        (void) s_file_error(filename, mode, errnum);
    }
    return filehandle;
}

/**
 *    Opens a file for binary reading.  This function calls
 *    file_open(filename, "rb").  It replaces fopen().
 *
 * \param filename
 *      Provides the name of the file to be opened.
 *
 * \return
 *      Returns the file pointer if the function succeeded.  Otherwise, a null
 *      pointer is returned.  The caller must check this value before
 *      proceeding to use the file-handle.
 */

std::FILE *
file_open_for_read (const std::string & filename)
{
    std::FILE * filehandle { nullptr };
    if (file_readable(filename))
        filehandle = file_open(filename, "rb");  /* open for reading only    */

    return filehandle;
}

/**
 *  A new function for reading a file. The mode parameter is checked for
 *  beginning with "r".
 */

std::FILE *
file_open_for_read (const std::string & filename, const std::string & mode)
{
    std::FILE * result { nullptr };
    if (mode[0] == 'r')
        result = file_open(filename, mode);

    return result;
}

/**
 *  A new function added to match file_open_for_read() with the mode
 *  parameter. It makes sure the mode starts with "w".
 */

std::FILE *
file_open_for_write (const std::string & filename, const std::string & mode)
{
    std::FILE * result { nullptr };
    if (mode[0] == 'w')
        result = file_open(filename, mode);

    return result;
}

/**
 *  Recreates a file for binary writing.  This function calls
 *  file_open(filename, "wb").  Replaces fopen().
 *
 * \note
 *      One might expect that this function should fail if the file already
 *      exists.  Indeed, that would be a nice function to have.  However, this
 *      function supports legacy code, and we can't modify what it does at
 *      this time.
 *
 * \param filename
 *      Provides the name of the file to be opened.
 *
 * \return
 *      Returns the file pointer if the function succeeded.  Otherwise, a null
 *      pointer is returned.  The caller must check this value before
 *      proceeding to use the file-handle.
 */

std::FILE *
file_create_for_write (const std::string & filename)
{
    return file_open(filename, "wb");
}

std::FILE *
file_open_for_write (const std::string & filename)
{
    return file_open(filename, "wb");
}

/**
 *  Gets the current date/time.
 *
 * \return
 *      Returns the current date and time as a string.
 */

std::string
current_date_time ()
{
    static char s_temp [64];
    static const char * const s_format { "%Y-%m-%d %H:%M:%S" };
    time_t t;
    std::memset(s_temp, 0, sizeof s_temp);
    time(&t);

    struct tm * tm { localtime(&t) };
    std::strftime(s_temp, sizeof s_temp - 1, s_format, tm);
    return std::string(s_temp);
}

/**
 *  Appends a string to file. If it does not exist, it is appended to.
 *  Very similar to file_append_log()!
 */

bool
file_append_string (const std::string & filename, const std::string & text)
{
    std::FILE * fptr { file_open(filename, "a") };
    bool result = not_nullptr(fptr);
    if (result)
    {
        size_t len { text.length() };
        size_t rc { fwrite(CSTR(text), sizeof(char), len, fptr) };
        if (rc < len)
        {
            file_error("Append failed", filename);
            result = false;
        }
        (void) file_close(fptr, filename);
    }
    return result;
}

/**
 *  Appends a string to file along with the filename and date. If it does not
 *  exist, it is appended to.  Very similar to file_append_log()!
 *
 * \param filename
 *      Provides the path, as applicable, and the file-name.
 *
 * \param text
 *      The text to be written to the file
 *
 * \param prepend_and_append
 *      If true (the default is false), then the file-name, date,
 *      time, and text are concatenated and appended to the file.
 *      Otherwise, the text is written as is.
 */

bool
file_write_string
(
    const std::string & filename,
    const std::string & text,
    bool prepend_and_append
)
{
    if (prepend_and_append)
    {
        std::string fulltext = filename;
        fulltext += "\n";
        fulltext += current_date_time();
        fulltext += "\n";
        fulltext += text;
        fulltext += "\n";
        return file_append_string(filename, fulltext);
    }
    else
    {
        std::FILE * fptr { file_open(filename, "w") };
        bool result { not_nullptr(fptr) };
        if (result)
        {
            size_t len { text.length() };
            size_t rc { fwrite(CSTR(text), sizeof(char), len, fptr) };
            if (rc < len)
            {
                file_error("Write failed", filename);
                result = false;
            }
            (void) file_close(fptr, filename);
        }
        return result;
    }
}

/**
 *  Each string in the list gets a newline appended to it, but only if
 *  one is not already present.
 */

bool
file_write_lines
(
    const std::string & filename,
    const lib66::tokenization & lines,
    bool prepend_and_append
)
{
    std::string linebuffer;
    for (const auto & t : lines)
    {
        linebuffer += t;
        if (t.back() != '\n')
            linebuffer += "\n";
    }
    return file_write_string(filename, linebuffer, prepend_and_append);
}

/**
 *  A faster version with no frills.
 */

bool
file_write_lines
(
    const std::string & filename,
    const lib66::tokenization & lines
)
{
    std::FILE * fptr { file_open(filename, "w") };
    bool result { not_nullptr(fptr) };
    if (result)
    {
        for (auto & t : lines)
        {
            std::string t2 { t };
            if (t2.back() != '\n')
                t2 += "\n";

            size_t len { t2.length() };
            size_t rc { fwrite(CSTR(t2), sizeof(char), len, fptr) };
            if (rc < len)
            {
                file_error("Write failed", filename);
                result = false;
                break;
            }
        }
        (void) file_close(fptr, filename);
    }
    return result;
}

/**
 *  Reads a file into a string.
 *
 * \param file
 *      Provides the name of the file to read.
 *
 * \return
 *      Returns all of the characters in the file.
 */

std::string
file_read_string (const std::string & file)
{
    std::string result;
    bool ok { file_name_good(file) };
    if (ok)
    {
        std::FILE * input { file_open_for_read(file) };
        if (not_nullptr(input))
        {
            int ci;
            while ((ci = fgetc(input)) != EOF)
            {
                result += char(ci);
            }
            (void) file_close(input, file);
        }
    }
    return result;
}

/**
 *  Reads a file into a vector of strings. Each element holds
 *  one line. Comment lines (lines starting with a "#") and
 *  empty lines are skipped. Newlines are stripped.
 *  However, comments at the end of the line are preserved
 *  and the color must ignore them.
 *
 *  This function is most useful in line-oriented files with short lines.
 *  One minor issue we ignore (for now) is if the lines are longer
 *  than 512.
 *
 * \param file
 *      Provides the name of the file to read.
 *
 * \param lines [out]
 *      Provides a vector of strings to be populated. It is
 *      not cleared; the caller should do that, if desired.
 *
 * \param trimlines
 *      If true, then white-space is removed at either end of the
 *      line. The default is false.
 *
 * \return
 *      Returns true if the lines vector is not empty.
 */

bool
file_read_lines
(
    const std::string & file,
    lib66::tokenization & lines,
    bool trimlines
)
{
    bool result { file_name_good(file) };
    if (result)
    {
        std::FILE * input { file_open_for_read(file) };
        if (not_nullptr(input))
        {
            size_t maxim { 512 };

            /*
             * char * destination { new (std::nothrow) char [maxim] };
             */

            char * destination { reinterpret_cast<char *>(malloc(maxim)) };
            if (is_nullptr(destination))
            {
                (void) file_close(input, file);
                return false;
            }
            for (;;)
            {
#if defined PLATFORM_WINDOWS || defined PLATFORM_MINGW
                ssize_t count { 0 };
                char * p { fgets(destination, maxim, input) };
                if (not_nullptr(p))
                    count = std::strlen(destination);
#else
                /*
                 * This getline() is *not* in the std namespace.
                 *
                 * WTF?  warning: Memory allocated by 'new[]' should be
                 * deallocated by 'delete[]', not 'getline()'
                 */

                ssize_t count { getline(&destination, &maxim, input) };
#endif
                if (count == 1)                 /* empty line, "\n" only    */
                {
                    continue;
                }
                else if (count > 1)
                {
                    std::string tmp { destination };
                    if (tmp[0] == '#')
                        continue;
                    else
                    {
                        tmp.pop_back();         /* remove the newline       */
                        if (trimlines)
                            tmp = trim(tmp);    /* trim before/after white  */

                        lines.push_back(tmp);
                    }
                }
                else
                    break;                      /* done or EOF              */
            }
            (void) file_close(input, file);

            /*
             * delete [] destination;
             */

            free(destination);
            result = ! lines.empty();
        }
        else
            result = false;
    }
    return result;
}

/**
 *  Closes a file opened by the file_open() functions. Replaces fclose().
 *
 * \param filehandle
 *      Provides the file-handle to be closed.
 *
 * \param filename
 *      Provides the name of the file to be closed.  Used only for error
 *      reporting.  If you don't care about it, pass in an empty string,
 *      which is the default value.
 *
 * \return
 *      Returns 'true' if the close operation succeeded.
 */

bool
file_close (std::FILE * filehandle, const std::string & filename)
{
    bool result { not_nullptr(filehandle) };
    if (result)
    {
        int rcode { fclose(filehandle) };
        result = s_file_error(filename, __func__, rcode);
    }
    else
    {
        /*
         * if (! filename.empty())
         *     errprintex(filename, "File");
         */
    }
    return result;
}

bool
file_delete (const std::string & filespec)
{
    bool result { ! filespec.empty() };
    if (result)
    {
        int rc { unlink(CSTR(filespec)) };
        result = rc != (-1);
        if (! result)
            file_error("Delete failed", filespec);
    }
    return result;
}

/**
 *  Copies a file to a file with a different name.  The file names can be
 *  absolute, or they can be relative.  This function will refuse to copy a
 *  file onto itself.
 *
 *  (This check is simply a check for string-equivalence of the names; the
 *  check does not try to figure out if the paths resolve to the same
 *  file-name and path, for now.  The get_full_path() function will work only
 *  if the file already exists.)
 *
 * \param oldfile
 *      The full path to the source file. Includes the path and the base-name
 *      of the file.
 *
 * \param newfile
 *      The full path to the destination file.
 *
 *      WRONG! FIX IN SEQ66 TOO. If there is no base file-name
 *      (e.g. "file.ext") then the base file-name of \a oldfile will be
 *      appended.
 *
 * \todo
 *      Consider fflush() to flush the user-space buffers provided by the C
 *      library, and then fsync() to have the kernel flush the file to disk,
 *      followed by fsync() on the directory itself to finish the process.
 *      See the Linux man pages [fflush(3), sync(2), and fsync(2)].
 *
 * \return
 *      Returns 'true' if all of the parameters were valid, and all of the
 *      operations succeeded.  Returns 'false' otherwise.
 */

bool
file_copy
(
    const std::string & oldfile,
    const std::string & newfile
)
{
    bool result { file_name_good(oldfile) && file_name_good(newfile) };
    if (result)
    {
        std::string destfilespec { newfile };
        std::string destpath;
        std::string destbase;
        result = filename_split(newfile, destpath, destbase);
        if (result)
        {
            if (destbase.empty())
            {
                std::string sourcebase { filename_base(oldfile) };
                destfilespec = filename_concatenate(destpath, sourcebase);
            }
        }

        /*
         * The destination file-specification, if the file does not already
         * exist, will result in a warning in get_full_path() and a
         * seemingly empty string to compare against.
         */

        bool ok { get_full_path(oldfile) != get_full_path(destfilespec) };
        if (result && ok)
        {
            std::FILE * input { file_open_for_read(oldfile) };
            if (not_nullptr(input))
            {
                bool okinput { false };
                bool okoutput { false };
                std::FILE * output { file_create_for_write(destfilespec) };
                if (not_nullptr(output))
                {
                    int ci;
                    while ((ci = fgetc(input)) != EOF)
                    {
                        int co = fputc(ci, output);
                        if (co == EOF)
                            break;
                    }
                    okoutput = file_close(output, destfilespec);
                }
                okinput = file_close(input, oldfile);
                result = okinput && okoutput;
            }
        }
    }
    return result;
}

/**
 *  Copies a file to a given directory. Unlike file_copy(), it does not
 *  split components. It's just a simple copy operation.
 *
 * \param sourcefile
 *      Provides either a file-name in the application's current working
 *      directory, or a full file specification to an existing file.
 *
 * \param path
 *      Provides the destination directory, which is verified to exist.
 *
 * \return
 *      Returns true if the file copying succeeded.
 */

bool
file_copy_to_path
(
    const std::string & sourcefile,
    const std::string & path
)
{
    bool result { file_exists(sourcefile) && file_is_directory(path) };
    if (result)
    {
        std::FILE * input { file_open_for_read(sourcefile) };
        if (not_nullptr(input))
        {
            bool okinput { false };
            bool okoutput { false };
            std::string unusedpath;
            std::string filebase;
            bool ok { filename_split(sourcefile, unusedpath, filebase) };
            if (ok)
            {
                std::string destfilespec
                {
                    filename_concatenate(path, filebase)
                };
                std::FILE * output { file_create_for_write(destfilespec) };
                if (not_nullptr(output))
                {
                    int ci;
                    while ((ci = fgetc(input)) != EOF)
                    {
                        int co = fputc(ci, output);
                        if (co == EOF)
                            break;
                    }
                    okoutput = file_close(output, destfilespec);
                }
                // okinput = file_close(input, sourcefile);
                // result = okinput && okoutput;
            }
            okinput = file_close(input, sourcefile);
            result = okinput && okoutput;
        }
    }
    return result;
}

/**
 *  Appends a character buffer to a file in the configuration directory.
 *  Useful for dumping error information, such as under PortMidi in Windows.
 *  Very similar to file_write_string()!
 *
 * \param filename
 *      Provides the full path to the file plus the file-name and
 *      file-extension.  One way to create such a path is using the
 *      xxx::config_filespec() function.
 *
 * \param data
 *      Provides the string data to write, already formatted and ready to go.
 *
 * \return
 *      Returns true if all steps in the process succeeded.
 */

bool
file_append_log
(
    const std::string & filename,
    const std::string & data
)
{
    std::string text { trim(data) };
    if (text.empty())
    {
        return true;                                /* no need to open      */
    }
    else
    {
        std::FILE * fp { file_open(filename, "a") }; /* open for appending  */
        bool result { not_nullptr(fp) };
        if (result)
        {
            std::string log { "\n" };
            log += current_date_time();
            log += "\n";
            log += text.data();
            log += "\n\n";

            size_t rc { fwrite(log.data(), sizeof(char), log.size(), fp) };
            if (rc < log.size())
            {
                file_error("Write failed", filename);
                result = false;
            }
            (void) file_close(fp, filename);
        }
        return result;
    }
}

/**
 *  Check if the file-name has a "/", or, in Windows, "\" or ":".  The latter
 *  case covers names like "C:filename.ext".
 *
 *  Obviously, this function otherwise assumes a well-formed file
 *  specification.
 *
 * \param filename
 *      The name of the file, to be tested.
 *
 * \return
 *      Returns true if any directory characters are found.
 */

bool
name_has_path (const std::string & filename)
{
    auto pos { filename.find_first_of("/") };
    bool result { pos != std::string::npos };
#if defined PLATFORM_WINDOWS
    if (! result)
    {
        pos = filename.find_first_of("\\");
        result = pos != std::string::npos;
        if (! result)
        {
            pos = filename.find_first_of(":");
            result = pos != std::string::npos;
        }
    }
#endif
    return result;
}

/**
 *  Detects if the filename contains a root path, rather than a relative
 *  path.  Using the circumflex (for /home/user) is treated as a root path.
 *
\verbatim
        ~/dir/dir2 ...          User's HOME directory.
        /dir/dir2 ...           System directory.
        \dir\dir2 ...           Windows root directory on current drive.
        C:[\dir-or-file...]     Windows root directory on specific drive.
        \\server\volume...      Windows Universal Naming Convention (UNC).
\endverbatim
 *
 *  Also, using the circumflex (for /home/user) is treated as a root path.
 */

bool
name_has_root_path (const std::string & filename)
{
    auto pos { filename.find_first_of("~/") };  /* "~" == "/home/usr"       */
    bool result { pos != std::string::npos };
#if defined PLATFORM_WINDOWS
    if (! result)
    {
        pos = filename.find_first_of("\\");     /* UNC/current drive root   */
        result = pos != std::string::npos;
    }
#endif
    if (result)
        result = pos == 0;                      /* path starts with "/~\"   */

#if defined PLATFORM_WINDOWS
    if (! result)
    {
        pos = filename.find_first_of(":");      /* C:                       */
        result = pos != std::string::npos;
        if (result)
            result = std::isalpha(filename[0]) && pos == 1;
    }
#endif
    return result;
}

/**
 *  Detect a legimate file extension in a file-name. Tricky!
 *
 *      -   .apprc                          The file-name is the extension.
 *      -   app.rc                          File-name extension present.
 *      -   app.local.rc                    File-name extension present.
 *      -   ~/.config/seq66/                No file-name extension.
 *      -   ~/.config/seq66/filename        No file-name extension.
 *      -   ~/.config/seq66/filename.ext    File-name extension present.
 *      -   ~/.config/seq66/file.name.ext   File-name extension present.
 *
 * \param filename
 *      Provides the file-name or full path specification. It is assumed to
 *      be normalized to UNIX format by normalize_path().
 *
 * \return
 *      Returns true or false as per the list above.
 */

bool
name_has_extension (const std::string & filename)
{
    auto spos { filename.find_last_of("/") };
    if (spos == std::string::npos)
        spos = 0;

    auto ppos { filename.find_first_of(".", spos) };
    bool result { ppos != std::string::npos };
    return result;
}

/**
 *  A function to ensure that the ~/.config/seq66 directory exists.  This
 *  function is actually a little more general than that, but it is not
 *  sufficiently general, in general, General.  Consider using
 *  make_directory_path(), defined elsewhere in this module.  This one is now
 *  static.
 *
 * \param pathname
 *      Provides the name of the path to create.  The parent directory of the
 *      final directory must already exist.
 *
 * \param mode
 *      The mode_t value for file permissions.
 *
 * \return
 *      Returns true if the path-name exists.
 */

#if defined PLATFORM_GNU
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

static bool
make_directory (const std::string & pathname, int mode)
{
    bool result { file_name_good(pathname) };
    if (result)
    {
        static struct stat st { };
#if 0
        {
#if defined PLATFORM_WINDOWS
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 /* and more for Linux! */
#else
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
#endif
        };
#endif
        if (S_STAT(CSTR(pathname), &st) == -1)
        {
#if defined PLATFORM_WINDOWS
            (void) mode;
            int rcode { S_MKDIR(CSTR(pathname)) };
#else
            int rcode { S_MKDIR(CSTR(pathname), mode) };
#endif
            result = rcode == 0;
            if (! result)
                file_error("mkdir() failed", pathname);
        }
    }
    return result;
}

/**
 *  Creates a directory based on its full directory path.  This function is a
 *  turbo version of the mkdir() and _mkdir() functions.  It ensures that the
 *  whole sequences of directories in a path-name are created, if they don't
 *  exist already.  In addition, the path-name parameter is massaged in
 *  whatever way is necessary, such as removing any terminating backslash.
 *  For now, since at least _mkdir() can handle either the '/' or the '\', we
 *  don't worry about converting to the '\' for DOS-like stuff.  In fact, for
 *  the Seq66 project, all paths are UNIX-style internally, and calling the
 *  normalize_path() function guarantees that.  The input pathname is in the
 *  form of:
 *
\verbatim
           /dir0/dir1/dir2/.../dirn/
           C:/dir0/dir1/dir2/.../dirn/
\endverbatim
 *
 *  The code works by temporarily converting each '/' character in sequence to
 *  a null, and seeing if the resulting entity (drive or directory) exists.
 *  If not, the attempt is made to create it.  If it succeeds, the null is
 *  converted back to a '/', and the next subdirectory is worked on, until all
 *  are done. For absolute UNIX or Windows paths, we do not remove the first
 *  slash.
 *
 * \bug
 *      This uses C calls.
 *
 *  Replaces and enhances:
 *
 *    -  _mkdir() [Microsoft]
 *    -  mkdir() [GNU].
 *
 * \param directory_name
 *      Provides the name of the directory to create.
 *
 * \param mode
 *      The mode_t value for file permissions. The default value is
 *      0755 i.e. rwx-rx-rx.
 *
 * \return
 *      Returns true if the create operation succeeded.  It also returns true
 *      if the directory already exists.
 */

bool
make_directory_path (const std::string & directory_name, int mode)
{
    bool result { file_name_good(directory_name) };
    std::string dirname { os_normalize_path(directory_name) };
    if (result)
    {
        if (file_exists(dirname))               /* directory already exists */
            return true;
    }
    if (result)
    {
        result = dirname.length() < S_MAX_PATH;
        if (! result)
            file_error("Path too long", dirname);
    }
    if (result)
    {
        char currdir [S_MAX_PATH];
        bool more { true };
        int slash { '/' };
        char * nextptr;                         /* just what it says!       */
        (void) std::strncpy(currdir, CSTR(dirname), sizeof currdir - 1);

        char * endptr { &currdir[0] };          /* start at the beginning   */
        char * ending { strchr(endptr, '\0') };
        do
        {
            nextptr = strchr(endptr, slash);    /* find next slash          */
            if (is_nullptr(nextptr))            /* if still not found ...   */
            {
                more = false;                   /* ...this is last subdir   */
                if (endptr < ending)            /* ...if not yet at end     */
                    nextptr = ending;           /* ...this will be the end  */
            }
            else
            {
                if (nextptr == endptr)
                {
                    ++endptr;
                    continue;
                }
            }
            if (not_nullptr(nextptr))
            {
                *nextptr = 0;                   /* make null terminator     */
                if (! file_exists(currdir))     /* subdirectory exists?     */
                {
                    if (! make_directory(std::string(currdir), mode))
                    {
                        /* more = */ result = false;
                        break;
                    }
                }
                if (more)
                {
                    *nextptr = char(slash);     /* restore the slash        */
                    endptr = nextptr + 1;       /* point just past slash    */
                }
            }
        } while (more);
    }
    return result;
}

/**
 *  Simply removes the initial path slash. Meant for playlist usage, and is
 *  very simplistic at this time.
 */

std::string
make_path_relative (const std::string & path)
{
    std::string result { path };
    auto spos { result.find_first_of(s_path_slashes) };
    if (spos == 0)
        result = result.substr(1);

    return result;
}

/**
 *  Deletes a directory based on its directory name.  This function first makes
 *  sure that the name is valid, using the file_name_good() function.
 *
 * Replaces:
 *
 *    -  _rmdir() [Microsoft]
 *    -  rmdir() [GNU].  Note, however, that file_delete() can be called and
 *      will work with both files and directories.
 *
 * \param filename
 *      Provides the name of the file to be deleted.
 *
 * \return
 *      Returns true if the delete operation succeeded.  It also returns true
 *      if the directory did not exist in the first place.
 */

bool
delete_directory (const std::string & filename)
{
    bool result { file_name_good(filename) };
    if (result)
    {
        if (file_exists(filename))
        {
            int rcode { S_RMDIR(CSTR(filename)) };
            if (rcode == (-1))
                result = s_file_error(filename, __func__, errno);
        }
    }
    return result;
}

/**
 *  Provides the path name of the current working directory.  This function is
 *  a wrapper for getcwd() and other such functions.  It obtains the current
 *  working directory in the application.
 *
 * \return
 *      The pointer to the string containing the name of the current
 *      directory.  This name is the full path name for the directory.  If an
 *      error occurs, then an empty string is returned.
 */

std::string
get_current_directory ()
{
    std::string result;
    char temp [ PATH_MAX ];
    char * cwd { S_GETCWD(temp, PATH_MAX) };    /* get current directory    */
    if (not_nullptr(cwd))
    {
        size_t len { strlen(cwd) };
        if (len > 0)
            result = cwd;
        else
            errprint("empty current directory name");
    }
    else
        errprint("current directory unavailable");

    return result;
}

/**
 *  Gets the parent directory of the given path-name. If there is none,
 *  then an empty string is returned. Note that this works whether the
 *  leaf is file or a sub-directory.
 */

std::string
get_parent_directory (const std::string & pathname)
{
    std::string result;
    if (! pathname.empty())
    {
        std::string path;
        std::string base;
        if (util::filename_split(pathname, path, base))
            result = path;
    }
    return result;
}

/**
 *  Given a path, relative or not, this function returns the full path.
 *  It uses the Linux function realpath(3), which returns the canonicalized
 *  absolute path-name.  For Windows, the function _fullpath() is used.
 *
 * TODO: make sure both Win/Lin calls get the result freed after use.
 *
 * \param path
 *      Provides the path, which may be relative.
 *
 * \param quiet
 *      If true (the default), don't emit a file-error message.
 *
 * \return
 *      Returns the full path.  If a problem occurs, the result is empty.
 */

std::string
get_full_path (const std::string & path, bool quiet)
{
    std::string result;                         /* default empty result     */
    if (file_name_good(path))
    {
#if defined PLATFORM_WINDOWS                    /* _MSVC not defined in Qt  */
        char * resolved_path { NULL };          /* what a relic!            */
        char temp [256];
        (void) quiet;                           /* FIXME */
        resolved_path = _fullpath(temp, CSTR(path), 256);
        if (not_NULL(resolved_path))
            result = resolved_path;
#else
        char * resolved_path { NULL };          /* what a relic!            */
#if defined PLATFORM_CYGWIN
        resolved_path = realpath_cyg(CSTR(path), NULL);
#else
        resolved_path = realpath(CSTR(path), NULL);
#endif
        if (not_NULL(resolved_path))
        {
            result = resolved_path;
            free(resolved_path);
        }
        else
        {
            if (! quiet)
            {
                /*
                 *  In Linux we could call string_errno(errno ).
                 */

#if defined PLATFORM_POSIX_API
                errno_t errnum { errno };
                std::string errmsg { "Warning: " };
                errmsg += string_errno(errnum);
                file_message(errmsg, path);
#else
                file_message("realpath() error", path);
#endif
            }

        }
#endif
    }
    return result;
}

/**
 *  Saves some code and improves readability.
 */

std::string
unix_normalize_path (const std::string & path)
{
    return normalize_path(path, true, true);
}

/**
 *  Makes sure that the path-name is a UNIX path, separated by forward slashes
 *  (the solidus), or a Windows path, separated by back slashes.  It also
 *  converts "~" to the user's HOME or LOCALAPPDATA directory.
 *
 * \param path
 *      Provides the path, which should be a full path-name.
 *
 * \param to_unix
 *      Defaults to true, which converts "\" to "/".  False converts in the
 *      opposite direction.
 *
 * \param terminate
 *      If true, tack on a final separator, if necessary. Defaults to false.
 *      Do not set to true if you know the path ends with a file-name.
 *
 * \return
 *      The possibly modified path is returned.  If path is not valid (e.g.
 *      the name of a console file handle), then an empty string is returned.
 */

std::string
normalize_path (const std::string & path, bool to_unix, bool terminate)
{
    std::string result;
    if (file_name_good(path))
    {
        result = path;

        auto circumpos { result.find_first_of("~") };
        if (circumpos != std::string::npos)
        {
            result.replace(circumpos, 1, user_home());
        }
        if (to_unix)
        {
            auto pos { path.find_first_of("\\") };
            if (pos != std::string::npos)
                std::replace(result.begin(), result.end(), '\\', '/');

            if (terminate && result.back() != '/')
                result += "/";
        }
        else
        {
            auto pos { path.find_first_of("/") };
            if (pos != std::string::npos)
                std::replace(result.begin(), result.end(), '/', '\\');

            if (terminate && result.back() != '\\')
                result += "\\";
        }
    }
    return result;
}

/**
 *  Shortens a file-specification to make sure it is no longer than the
 *  provided length value.  This is done by removing character in the middle,
 *  if necessary, and replacing them with an ellipse.
 *
 *  This function operates by first trying to find the <code> /home </code>
 *  directory.  If found, it strips off <code> /home/username </code> and
 *  replace it with the Linux <code> ~ </code> replacement for the <code>
 *  $HOME </code> environment variable.  This function assumes that the
 *  "username" portion <i> must </i> exist, and that there's no goofy stuff
 *  like double-slashes in the path.
 *
 * \param fpath
 *      The file specification, including the full path to the file, and the
 *      name of the file.
 *
 * \param leng
 *      Provides the length to which to limit the string. Defaults
 *      to 72, which will fit on a line in a normal-sized (80)
 *      console window.
 *
 * \return
 *      Returns the fpath parameter, possibly shortened to fit within the
 *      desired length.
 */

std::string
shorten_file_spec (const std::string & fpath, int leng)
{
    std::string home { user_home() };
    std::string newhome { "~" };
    std::string newpath { fpath };
    if (contains(fpath, home))
        newpath = newpath.replace(0, home.length(), newhome);

    std::size_t pathsize { newpath.size() };
    if (pathsize <= std::size_t(leng))
    {
        return newpath;
    }
    else
    {
        std::string ellipse { "..." };
        std::size_t halflength
        {
            (std::size_t(leng) - ellipse.size()) / 2 - 1
        };
        std::string result { newpath.substr(0, halflength) };
        std::string lastpart { newpath.substr(pathsize - halflength - 1) };
        result += ellipse + lastpart;
        return result;
    }
}

/**
 *  Normalize as per the OS for which this module was built.
 *
 * \param path
 *      Provides the path, which should be a full path-name.
 *
 * \param terminate
 *      If true, tack on a final separator, if necessary. Defaults to false.
 *      Do not set to true if you know the path ends with a file-name.
 *
 * \return
 *      The possibly modified path is returned.
 */

std::string
os_normalize_path (const std::string & path, bool terminate)
{
#if defined PLATFORM_UNIX
    bool to_unix { true };
#else
    bool to_unix { false };
#endif

    return normalize_path(path, to_unix, terminate);
}

/**
 *  Makes sure the path is using the proper separators, and that a separator
 *  appears at the end.  The path is trimmed and normalized, but not
 *  terminated.  Compare to the clean_path() function.
 *
 * \param file
 *      The file-name to fix.  Assumed to be a file name.
 *
 * \param tounix
 *      Use UNIX conventions for the path separator/terminator.  Defaults to
 *      true.
 *
 * \return
 *      Returns the possibly-modified file-name.
 */

std::string
clean_file (const std::string & file, bool to_unix)
{
    std::string result { file };
    (void) trim(result, CFG66_TRIM_CHARS_QUOTES);
    return normalize_path(result, to_unix, false);      /* no added slash   */
}

/**
 *  Makes sure the path is using the proper separators, and that a separator
 *  appears at the end.  The path is trimmed, normalized, and then properly
 *  terminated.  Compare to the clean_file() function.
 *
 * \param path
 *      The path-name to fix.  Assumed to be a directory name.
 *
 * \param tounix
 *      Use UNIX conventions for the path separator/terminator.  Defaults to
 *      true.
 *
 * \return
 *      Returns the possibly-modified path.
 */

std::string
clean_path (const std::string & path, bool to_unix)
{
    std::string result { path };
    (void) trim(result, CFG66_TRIM_CHARS_QUOTES);
    return normalize_path(result, to_unix, true);       /* an added slash   */
}

std::string
append_file
(
    const std::string & path,
    const std::string & filename,
    bool to_unix
)
{
    std::string result { path };
    if (! result.empty())
    {
        (void) rtrim(result, CFG66_TRIM_CHARS_PATHS);
        result += to_unix ? unix_path_slash() : os_path_slash();
    }
    result += filename;
    return normalize_path(result, to_unix, false);
}

/**
 *  Concatenates paths.  Used by playlist processing only at present.
 *  Compare this function to pathname_concatenate().
 *
 *  The paths are first trimmed of white-space.  The beginning path retains any
 *  path characters (forward or backward slash it has at the start and end of the
 *  path. If it doesn't have one at the end, one is added.
 *
 *  The second path is stripped of any slash it has at the beginning, converting
 *  it to a relative path. An end slash is added, if necessary.
 *
 *  Compare this function to pathname_concatenate().
 */

std::string
append_path
(
    const std::string & path,
    const std::string & pathname,
    bool to_unix
)
{
    std::string result { path };
    std::string pn { pathname };
    char slash { to_unix ? unix_path_slash() : os_path_slash() };
    if (! result.empty())
    {
        (void) trim(result);                            /* whitespace out   */

        auto spos { result.find_last_of(s_path_slashes) };
        auto endindex { result.length() - 1 };
        if (spos == std::string::npos || spos != endindex)
            result += slash;
    }
    if (! pn.empty())
    {
        (void) trim(pn);
        (void) ltrim(pn, CFG66_TRIM_CHARS_PATHS);

        auto spos { pn.find_last_of(s_path_slashes) };
        auto endindex { pn.length() - 1 };
        if (spos == std::string::npos || spos != endindex)
            pn += slash;
    }
    result += pn;
    return normalize_path(result, to_unix, true);
}

/**
 *  Cleans up the path to make sure it is either valid or empty, and then
 *  appends the base file-name (generally in the format "base" or
 *  "base.extension") to it.
 *
 *  This function works solely using UNIX conventions, it is for internal use.
 *
 *  If desired, it can be converted to Windows conventions using
 *  os_normalize_path().
 */

std::string
filename_concatenate (const std::string & path, const std::string & filebase)
{
    std::string result { clean_path(path) };        /* also adds end slash  */
    std::string base { filename_base(filebase) };   /* strip existing path  */
    result += base;
    return result;
}

std::string
filename_concatenate
(
    const std::string & path,
    const std::string & base,
    const std::string & ext
)
{
    std::string result { filename_concatenate(path, base) };
    result = file_extension_set(result, ext);
    return result;
}

/**
 *  This function concatenates two paths robustly, if not efficiently.
 *  Compare this function to append_path().
 *
 * \param path0
 *      The main path, which can be a root path or a relative path. It is
 *      modified only to add a terminating slash, if necessary.
 *
 * \param path1
 *      The second path, which can only be a relative path (or a base
 *      filename such as "x.ext").  If it starts with a slash, that is
 *      removed.
 *
 * \return
 *      Returns the two paths:  path0 + "/" + path1 + "/", where the slashes
 *      are added only if not already present.
 */

std::string
pathname_concatenate (const std::string & path0, const std::string & path1)
{
    std::string result { clean_path(path0) };
    std::string cleanpath1 { clean_path(path1) };
    if (cleanpath1[0] == '/')
        cleanpath1 = cleanpath1.erase(0, 1);

    result += cleanpath1;
    return result;
}

/**
 *  Assembles a destination path. Note that util::filename_split()
 *  will split off the last subdirectory of a path if it does not
 *  contain an extension marker (a period).
 *
 *  Used in ftswalker and filewalker.
 *
 * \param source
 *      This is a path or file-specification as obtain via fts_read(),
 *      which must have a path component. Examples: "tests/data/fts/session_2"
 *      or "tests/data/fts/session_2/session.fts"
 *
 * \param target
 *      Provides the destination directory, such as "build/tests/session_2".
 *
 * \return
 *      Returns the assembled string, such as
 *      "build/tests/session_2/session.fts". If empty, something was
 *      amiss.
 */

std::string
filename_target
(
    const std::string & source,
    const std::string & target
)
{
    std::string result;
    if (! source.empty() && ! target.empty())
    {
        std::string path;
        std::string base;
        if (util::filename_split(source, path, base))
            result = util::filename_concatenate(target, base);
        else
            result = util::filename_concatenate(target, source);
    }
    return result;
}

/**
 *  This function is a kind of inverse of filename_concatenate().  Note that
 *  it does not split out the file-extension.  Also note that the results are
 *  in UNIX convention.  And there isn't any error checking for empty input or
 *  results.
 *
 * \param fullpath
 *      The putative full file-specification, including path and base-name.
 *      Assumed to be trimmed of white-space on both ends.
 *
 * \param [out] path
 *      The destination for the path portion of the full path.
 *
 * \param [out] filebase
 *      The destination for the base-name (xxxx.yyy) portion of the full path.
 *
 * \return
 *      Returns true if there was a path in the filename, as indicated by the
 *      presence of a "/".  False is returned otherwise, and the \a fullpath
 *      argument is copied to the \a filebase destination parameter and the \a
 *      path argument is cleared.
 */

bool
filename_split
(
    const std::string & fullpath,
    std::string & path,
    std::string & filebase
)
{
    std::string temp { normalize_path(fullpath) };
    auto spos { temp.find_last_of("/") };
    bool result { spos != std::string::npos };
    path.clear();
    filebase.clear();
    if (result)
    {
        auto pos { spos + 1 };
        path = temp.substr(0, pos);                     /* include slash    */
        filebase = temp.substr(pos, temp.length() - pos);
    }
    else
        filebase = fullpath;

    return result;
}

/**
 *  This function also splits out the file extension.
 */

bool
filename_split_ext
(
    const std::string & fullpath,
    std::string & path,                         /* can end up empty         */
    std::string & filebare,                     /* will not have extension  */
    std::string & ext                           /* can end up empty         */
)
{
    std::string filebase;                               /* not filebare :-) */
    bool result { filename_split(fullpath, path, filebase) };
    bool ok { ! filebase.empty() };
    ext.clear();
    if (ok)
    {
        auto hpos { filebase.find_first_of(".") };
        auto ppos { filebase.find_last_of(".") };
        if (hpos == ppos && hpos == 0)                  /* one dot at start */
        {
            filebare = filebase;
        }
        else
        {
            if (ppos != std::string::npos)
            {
                filebare = filebase.substr(0, ppos);
                ext = filebase.substr(ppos, filebase.length() - ppos);
            }
            else
                filebare = filebase;
        }
    }
    return result;
}

/**
 *  Replaces the path in a full file specification. This function is useful
 *  in doing a "save-as" operation to a different destination.
 *
 * \param fullpath
 *      The full file specification to be modified.
 *
 * \param newpath
 *      Provides the replacement path.
 *
 * \return
 *      Returns the modified file specification.
 */

std::string
file_path_set (const std::string & fullpath, const std::string & newpath)
{
    std::string path;
    std::string filebase;
    (void) filename_split(fullpath, path, filebase);
    return filename_concatenate(newpath, filebase);
}

/**
 *  Replaces the file-name in a full file specification. This function is useful
 *  in doing a "save-as" operation.
 *
 * \param fullpath
 *      The full file specification to be modified.
 *
 * \param newfile
 *      Provides the replacement file name.
 *
 * \return
 *      Returns the modified file specification.
 */

std::string
file_base_set (const std::string & fullpath, const std::string & newbase)
{
    std::string path;
    std::string filebase;
    (void) filename_split(fullpath, path, filebase);
    return filename_concatenate(path, newbase);
}

/**
 *  Uses filename_split to extract only the path in of the file
 *  specification.
 *
 * \param fullpath
 *      The full file-specification from which to extract.
 *
 * \return
 *      Returns the path, if any.
 */

std::string
filename_path (const std::string & fullpath)
{
    std::string result;
    std::string base;
    (void) filename_split(fullpath, result, base);
    return result;
}

/**
 *  Uses filename_split to extract only the base part of the file
 *  specification ("xxxx.yyy").
 *
 * \param fullpath
 *      The path name from which to extract.
 *
 * \param noext
 *      If set to true (the default is false), then the extenstion (".yyy") is
 *      also stripped.
 */

std::string
filename_base (const std::string & fullpath, bool noext)
{
    std::string result;
    std::string path;
    (void) filename_split(fullpath, path, result);
    if (noext)
    {
        auto dpos { result.find_last_of(".") };
        bool ok { dpos != std::string::npos };
        if (ok)
            result = result.substr(0, dpos);
    }
    return result;
}

/**
 *  Gets a file extension, defined simply as the text after the last period
 *  in the path.
 *
 *  We could use libmagic to determine the actual file type, but that is
 *  probably overkill for our purposes.
 *
 * \param path
 *      Provides the file name or the full path to the file.
 *
 * \return
 *      Returns the file extension without the period.  If there was no
 *      period, then an empty string is returned.
 */

std::string
file_extension (const std::string & path)
{
    std::string result;
    auto ppos { path.find_last_of(".") };
    if (ppos != std::string::npos)
    {
        auto len { path.length() - 2 };         /* incorrect, works anyway  */
        result = path.substr(ppos + 1, len);
    }
    return result;
}

/**
 *  Same as above, except the '.' is preserved.
 */

std::string
file_dot_extension (const std::string & path)
{
    std::string result;
    auto ppos = path.find_last_of(".");
    if (ppos != std::string::npos)
        result = path.substr(ppos);

    return result;
}

/**
 *  This function makes sure that the file-extension of the given path is set
 *  to the given extension parameter. Styles that need to be handled:
 *
 *  -   name or name.ext
 *  -   /dir0/dir1/name[.ext]
 *  -   /home/user/.config/seq66/qseq66[.ext]
 *  -   /dir0/dir1/dir2.xyz/name
 *  -   /dir0/dir1/name/
 *
 * \param path
 *      Provides the path-name, which can have an extension, or not. It can
 *      also be a simple base filename, with no path.
 *
 * \param ext
 *      Provides the desired extension. It must include the period, as in
 *      ".ctrl". If this parameter is empty, and an extension exists, it is
 *      stripped off. The default value is empty.
 *
 * \return
 *      Returns a copy of the augmented (or extension-stripped) string.
 */

std::string
file_extension_set (const std::string & path, const std::string & ext)
{
    std::string result;
    if (! path.empty())
    {
        std::string pathspec;
        std::string filebare;
        std::string extdummy;
        bool ok { filename_split_ext(path, pathspec, filebare, extdummy) };
        if (ok)
            result = pathspec;

        result += filebare;
        result += ext;
    }
    return result;
}

/**
 *  Sees if file-extensions match, case-insensitively.
 *
 * \param path
 *      Provides the file name or the full path to the file.
 *
 * \param target
 *      Provides the file extension to match against, with or without the
 *      period. The period is removed before the check.
 *
 * \return
 *      Returns true if the file extensions match.
 */

bool
file_extension_match (const std::string & path, const std::string & target)
{
    std::string tar { target };
    std::string ext { file_extension(path) };   /* path ext without period  */
    if (tar[0] == '.')
    {
        auto len { tar.length() - 1 };
        tar = tar.substr(1, len);
    }
    return strcasecompare(ext, tar);
}

/**
 *  Sets the current directory for the application.  A wrapper replacement for
 *  chdir() or _chdir().  It sets the current working directory in the
 *  application.  This function is necessary in order to make sure the current
 *  working directory is a safe place to work.
 *
 * \return
 *      Returns true if the path name is good, and the chdir() call succeeded.
 *      Otherwise, false is returned.
 *
 * \param path
 *      The full or relative name of the directory.
 */

bool
set_current_directory (const std::string & path)
{
    bool result { false };
    if (! path.empty())
    {
        int rcode { S_CHDIR(CSTR(path)) };
        result = is_posix_success(rcode);
        if (! result)
            file_error("chdir() failed", path);
    }
    return result;
}

/**
 *  An alternative on Linux to using either /proc/self/exe or argv[0] is using
 *  the information passed by the ELF interpreter, made available by glibc.
 *  The getauxval() function is a glibc extension; check so that it doesn't
 *  return NULL (indicating that the ELF interpreter hasn't provided the
 *  AT_EXECFN parameter). This is never actually a problem on Linux.
 */

std::string
executable_full_path ()
{
    std::string result;

#if defined PLATFORM_GLIBC        /* TO DO!!!!                        */
    const char * p { (const char *) getauxval(AT_EXECFN) };
    if (not_nullptr(p))
    {
        result = p;
    }
#endif

    return result;
}

/**
 *  Looks at an argv[0] string and determines the base location of the
 *  installation of the application.
 *
 * Include:
 *
 *      -   Windows
 *          -   C:/Qt/Qt5.12.9/5.12.9/mingw73_32/include
 *          -
 *      -   Linux
 *          -   /usr/include
 *          -   /usr/include/glib-2.0
 *          -   /usr/local/include/seq66
 *          -   /usr/lib/x86_64-linux-gnu/glib-2.0/include (minimal)
 *          -   /usr/share/cmake-3.16/include (minimal)
 *
 * Library:
 *
 *      -   Linux
 *          -   /usr/lib/python
 *          -   /usr/local/lib/seq66
 *
 * Binary:
 *
 *      -   Windows
 *          -   C:/Program Files (x86)/<appname>
 *          -   C:/Program Files/<appname>
 *      -   Linux
 *          -   /usr/bin
 *          -   /usr/local/bin
 *
 * Documents:
 *
 *      -   Windows
 *          -   C:/Program Files (x86)/Seq66/data/share/doc (correct???)
 *      -   Linux
 *          -   /usr/local/share/doc/seq66
 *
 * Data (besides documents):
 *
 *      -   Windows
 *          -   C:/Program Files (x86)/Seq66/data
 *          -   C:/Program Files/Seq66/data
 *      -   Linux
 *          -   /usr/share/seq66 (icons, other data files)
 *          -   /usr/local/share/seq66 (icons, other data files)
 *
 *      For both, just append the specific data directory.
 *
 * To do:
 *
 *      -   UNC paths: "//server/name" or "\\server\name"
 *
 * \param arg0
 *      Provides what is assumed to be the path to the application's
 *      location taken from argv[0].
 *
 * \return
 *      Returns the main location of the application.
 */

std::string
installed_prefix (const std::string & arg0)
{
    std::string result;
#if defined PLATFORM_WINDOWS
    std::string search1 { "C:\\Program Files (x86)\\" };
    std::string search2 { "C:\\Program Files\\" };
    search1[0] = search2[0] = arg0[0];              /* actual drive letter  */
#else
    std::string search1 { "/usr/local/" };
    std::string search2 { "/usr/" };
#endif

    std::string::size_type pos { arg0.find(search1) };
    if (pos != std::string::npos && pos == 0)
    {
        result = search1;
    }
    else
    {
        std::string::size_type pos { arg0.find(search2) };
        if (pos != std::string::npos && pos == 0)
            result = search2;
    }
    return result;
}

/**
 *  This function cannot assume that the executable name is identical to the
 *  package name. For example, the executable is "qseq66", but the package is
 *  "seq66-0.99".
 *
 *      -   Windows
 *          -   C:/Program Files (x86)/Seq66/data
 *          -   C:/Program Files/Seq66/data
 *      -   Linux
 *          -   /usr/share/seq66 (icons, other data files)
 *          -   /usr/local/share/seq66 (icons, other data files)
 *
 *  These are basically Seq66 conventions. Wish they were a little more
 *  uniform.
 *
 * \param arg0
 *      Source for the prefix directory only.
 *
 * \param pkgname
 *      Package subdirectory name. We cannot rely on the arg0 to get the
 *      package name, because the name of the executable might be different.
 *
 * \param subdir
 *      Optional add-on directory, such as data.
 */

std::string
installed_data_path
(
    const std::string & arg0,
    const std::string & pkgname,
    const std::string & subdir
)
{
    std::string prefix { installed_prefix(arg0) };  /* ends with separator  */
#if defined PLATFORM_WINDOWS
    prefix += pkgname;
    prefix += path_slash();
    if (! subdir.empty())
        prefix += subdir;                       /* "data" or ? "data/share" */
#else
    prefix += "share";
    prefix += path_slash();
    prefix += pkgname;
    prefix += path_slash();
    if (! subdir.empty())
        prefix += subdir;
#endif
    return prefix;
}

/**
 *  Assembles a path from a vector of subdirectories. Each subdirectory
 *  should be unadorned with path separator, except for paths that start
 *  at the root directory. Some examples showing the parts:
 *
 *      -   /usr  /  share  /  doc  /  seq66-0.99
 *      -   tests / data  /  fts
 *      -   user_home()  /  .config  /  seq66
 *      -   C:  \  Users  \  ca  \  AppData  \  Local
 *
 * \param subs
 *      Contains a vector of subdirectories to be concatenated.
 *
 * \param last_is_file
 *      If true (the default is false), then the last entry is an
 *      actual file, and does not get the ending path separator.
 *      The presence of a dot in the string cannot be used to
 *      indicate this.
 */

std::string
file_build_path (const lib66::tokenization & subs, bool last_is_file)
{
    std::string result;
    std::size_t sz { subs.size() };
    if (sz > 0)
    {
        std::size_t index { 0 };
        std::size_t ending_index
        {
            last_is_file ?
                std::numeric_limits<std::size_t>::max() : sz - 1
        };
        for (auto s : subs)
        {
            result += subs[index];
            if (index == ending_index)
                break;

            result += path_slash();
        }
    }
    return result;
}

/**
 *  Assures that a file-specification uses the desired path separator.
 *
 * \param path
 *      Provides a path such as "/usr/local/share" or "C:\Users\ca\AppData".
 *
 * \param to_unix
 *      If true (the default), then the path is converted (if necessary)
 *      to UNIX conventions. Otherwise, to Windows conventions.
 *
 * \return
 *      Returns the fixed path, which will be unchanged if no changes were
 *      needed.
 */

std::string
file_path_fix (const std::string & path, bool to_unix)
{
    std::string result { path };
    char oldseparator { '/' };              /* UNIX directory separator     */
    char newseparator { '\\' };             /* Windows directory separator  */
    if (to_unix)                            /* swap them                    */
    {
        oldseparator = '\\';
        newseparator = '/';
    }

    std::string::size_type spos { result.find_first_of(oldseparator) };
    if (spos != std::string::npos)
    {
        do
        {
            result[spos] = newseparator;
            spos = result.find_first_of(oldseparator, spos + 1);

        } while (spos != std::string::npos);
    }
    return result;
}

/**
 *  Construct a PATH-style string from a list of path strings.
 */

std::string
file_path_env_variable (const lib66::tokenization & paths)
{
    std::string result;
    if (paths.size() > 0)
    {
        for (const auto & p : paths)
        {
            result += p;
            result += path_env_separator();
        }
    }
    return result;
}

/**
 *  Assures that a PATH-like string uses the desired search-path separator.
 *  After that, it assures the subdirectory separators are also fixed.
 *
 * \param pathenv
 *      Provides a PATH-style string such as "/etc:/usr/share:/usr/local/share"
 *      or "C:\bin;C:\User\ca\bin".
 *
 * \param to_unix
 *      If true (the default), then the path is converted (if necessary)
 *      to UNIX conventions. Otherwise, to Windows conventions.
 *
 * \return
 *      Returns the fixed path, which will be unchanged if no changes were
 *      needed.
 */

std::string
file_path_env_fix (const std::string & pathenv, bool to_unix)
{
    std::string result { pathenv };
    char oldseparator { ':' };              /* UNIX PATH separator          */
    char newseparator { ';' };              /* Windows PATH separator       */
    if (to_unix)
    {
        oldseparator = ';';
        newseparator = ':';
    }

    std::string::size_type spos { result.find_first_of(oldseparator) };
    if (spos != std::string::npos)
    {
        do
        {
            result[spos] = newseparator;
            spos = result.find_first_of(oldseparator, spos + 1);

        } while (spos != std::string::npos);
    }
    return file_path_fix(result, to_unix);
}

/**
 *  A C++ wrapper for std::getenv().
 *
 * \param v
 *      Provides the name of the environment variable to look up.
 *
 * \return
 *      Returns the value of the environment, or an empty string
 *      if the variable was not found, or was set to an empty value.
 */

std::string
get_env (const std::string & v)
{
    std::string result;
    if (! v.empty())
    {
        char * env { std::getenv(CSTR(v)) };
        if (not_nullptr(env))
            result = std::string(env);
    }
    return result;
}

/**
 *  A C++ wrapper for setenv(), which is not in the std namespace.
 *
 * \param v
 *      Provides the name of the environment variable to look up.
 *
 * \param value
 *      Provides the value to be assigned to that environment variable.
 *
 * \param overwrite
 *      If true, then an existing value for that environment variable will be
 *      overwritten, The default value is true.
 *
 * \return
 *      Returns true if the value change succeeded.
 */

bool
set_env
(
    const std::string & v,
    const std::string & value,
    bool overwrite
)
{
    bool result { ! v.empty() };
    if (result)
    {
#if defined PLATFORM_WINDOWS
        std::string setting { v + "=" + value };
        int rc { _putenv(CSTR(setting)) };
        (void) overwrite;
#else
        int rc { setenv(CSTR(v), CSTR(value), overwrite ? 1 : 0) };
#endif
        result = rc == 0;
        if (! result)
            util::error_message("set_env() failed", v);
    }
    return result;
}

/**
 *  Gets the user's $HOME (Linux) or $LOCALAPPDAT (Windows) directory from the
 *  current environment.
 *
 * getenv("HOME"):
 *
 *      -   Linux returns "/home/ca".  Append "/.config/seq66".
 *      -   Windows returns "\Users\ca".  A better value than HOMEPATH
 *          is LOCALAPPDATA, which gives us most of what we want:
 *          "C:\Users\ca\AppData\Local", and then we append simply
 *          "seq66".  However, this inconsistency is annoying. So now
 *          we provide separate functions for home versus the standard
 *          configuration directory for a Windows or Linux user.
 *
 * \param appfolder
 *      If not empty (the default) then the parameter is appended to the
 *      path that is returned.
 *
 * \return
 *      Returns the value of $HOME, such as "/home/user" or "C:\Users\user".
 *      Notice the lack of a terminating path-slash.  If std::getenv() fails,
 *      an empty string is returned. The value is normalized to use the
 *      UNIX path separator.
 */

std::string
user_home (const std::string & appfolder)
{
    std::string result;

#if defined PLATFORM_WINDOWS
    char * env { std::getenv(CSTR(s_env_homedrive)) };
    if (not_nullptr(env))
    {
        char * env2 { std::getenv(CSTR(s_env_homepath)) };
        if (not_nullptr(env2))
        {
            result += env;              /* "C:"                             */
            result += env2;             /* "\Users\username"                */
        }
    }
#else
    result = get_env(s_env_home);
#endif

    if (result.empty())
    {
        file_error("std::getenv() failed", "HOME");
    }
    else
    {
        result = normalize_path(result);
        if (! appfolder.empty())
            result = filename_concatenate(result, appfolder);
    }
    return result;
}

/**
 *  Similar to user_home(), but tacks on the standard configuration directory
 *  for Linux or Windows. Again, there is no slash at the end.
 *
 * \param appfolder
 *      If not empty (the default) then the parameter is appended to the
 *      path that is returned.
 *
 * \return
 *      Returns the value of $HOME, such as "/home/user" or
 *      "C:\Users\user\AppData\Local".  Notice the lack of a terminating
 *      path-slash.  If std::getenv() fails, an empty string is returned. The
 *      value is normalized to use the UNIX path separator.
 */

std::string
user_config (const std::string & appfolder)
{
    std::string result;
#if defined PLATFORM_WINDOWS
    char * env { std::getenv(CSTR(s_env_config)) };         /* tricky code  */
    if (not_nullptr(env))
    {
        result = env;                   /* C:\Users\username\AppData\Local  */
        result = normalize_path(result);
    }
#else
    result = user_home();
    if (! result.empty())
        result = filename_concatenate(result, s_env_config);
#endif

    if (result.empty())
        file_error("std::getenv() failed", "CONFIG");
    else if (! appfolder.empty())
            result = filename_concatenate(result, appfolder);

    return result;
}

/**
 *  Strips off the "HOME" parts of the user config directory for use
 *  as the default "session" directory. For Linux, what is effectively
 *  stripped for Linux is "/home/username/" which yields ".config".
 *  For Windows it is "C:/Users/username/", which yields "AppData/Local".
 *
 * \param appfolder
 *      If not empty, this value is concatenated to the result.
 *
 * \return
 *      Returns the relative location of the "config" portion of the user's
 *      home directory.
 */

std::string
user_session (const std::string & appfolder)
{
#if defined PLATFORM_WINDOWS
    std::string result { user_config() };
    if (! result.empty())
    {
        auto spos0 { result.find_first_of("/") };
        if (spos0 != std::string::npos)
        {
            auto spos1 { result.find_first_of("/", spos0 + 1) };
            if (spos1 != std::string::npos)
            {
                auto spos2 { result.find_first_of("/", spos1 + 1) };
                if (spos2 != std::string::npos)
                {
                    result = result.substr(spos2 + 1);
                    if (! appfolder.empty())
                        result = filename_concatenate(result, appfolder);
                }
            }
        }
    }
#else
    std::string result { ".config" };
    if (! appfolder.empty())
        result = filename_concatenate(result, appfolder);
#endif
    return result;
}

/**
 *  Given a list of potential directories, try to find a given file in them.
 *
 * \param dirlist
 *      A list of directories to search.
 *
 * \param filename
 *      The base name ("name.ext") of the file to find.
 *
 * \return
 *      Returns the full file-specification to get the file, if found.
 *      Otherwise, it returns an empty string.
 */

std::string
find_file
(
    const lib66::tokenization & dirlist,
    const std::string & filename
)
{
    std::string result;
    if (dirlist.size() > 0 && ! filename.empty())
    {
        for (const auto & folder : dirlist)
        {
            if (folder.empty())
            {
                break;
            }
            else
            {
                std::string fullspec
                {
                    filename_concatenate(folder, filename)
                };
                if (file_exists(fullspec))
                {
                    result = fullspec;
                    break;
                }
            }
        }
    }
    return result;
}

/**
 *  This function uses glob(3) to obtain a list of all the files that
 *  match the wild-path.
 *
 * \param wildpath
 *      Provides a wild-card to search for. A simple one like "*.png"
 *      will look for all PNG files in the current working directory
 *      for the application. One with a path
 *      (e.g. "~/.config/seq66/ *.png) will search in that directory.
 *
 * \param [inout] filelist
 *      Provides a string-vector for storing the results.
 *
 * \param append
 *      Normally false, this value causes the file-list to be cleared
 *      first.  Use true to accumulate wildcard matches in the list.
 *
 * \return
 *      Returns true if matches were found.
 */

bool
get_wildcards
(
    const std::string & wildpath,
    lib66::tokenization & filelist,
    bool append
)
{
    bool result { ! wildpath.empty() };
    if (result)
    {
#if defined PLATFORM_WINDOWS
        (void) filelist;
        (void) append;
        util::error_message("get_wildcards() not implemented on Windows");
        result = false;
#else
        int flags { GLOB_ERR };
        flags |= GLOB_TILDE;
        glob_t g;
        int rc { glob(CSTR(wildpath), flags, nullptr, &g) };
        if (rc != 0)
        {
            result = false;
        }
        else
        {
            if (! append)
                filelist.clear();

            for (std::size_t i = 0; i < g.gl_pathc; ++i)
                filelist.push_back(g.gl_pathv[i]);
        }
        globfree(&g);
#endif
    }
    return result;
}

/**
 *  Copies a list of files to a directory, which must exist.
 */

bool
file_list_copy
(
    const std::string & destpath,
    const lib66::tokenization & filelist
)
{
    int count { 0 };
    bool ok { file_exists(destpath) };
    if (ok)
    {
        for (auto & f : filelist)
        {
            ok = file_copy_to_path(f, destpath);
            if (ok)
                ++count;
            else
                break;
        }
    }
    return count == int(filelist.size());
}

/**
 * This free function supports the searchpath object.
 */

bool
export_search_path
(
    const std::string & basedir,
    const std::string & varname,
    const std::string & dir
)
{
    std::string path { util::get_env(varname) };
    bool result { ! path.empty() };
    if (result)
    {
        path = filename_concatenate(path, basedir);
        path = filename_concatenate(path, dir);
        set_env(varname, path);
    }
    return result;
}

/*--------------------------------------------------------------------------
 * Functions that support nsm66. From NSM's file module, "file_" prepended.
 *--------------------------------------------------------------------------*/

/**
 *  Returns the modification time of the file as an integer.
 */

unsigned long
file_modification_time (const std::string & fname)
{
    unsigned long result { 0 };
    if (file_name_good(fname))
    {
        stat_t st;
        result = S_STAT(CSTR(fname), &st) == 0 ? st.st_mtime : 0 ;
    }
    return result;
}

/**
 *  Returns true if file_1 is newer than file_2, or if file_2 does not
 *  exist. If neither exists, then false is returned.
 */

bool
file_is_newer (const std::string & file_1, const std::string & file_2)
{
    return file_modification_time(file_1) > file_modification_time(file_2);
}

bool
file_descriptor_touch (int fd)
{
    bool result { fd >= 0 };
    if (result)
    {
#if defined PLATFORM_WINDOWS
        util::error_message("Windows cannot 'touch' file descriptor");
        result = false;
#else
        stat_t st;
        if (S_FSTAT(fd, &st) == 0)
            S_FCHMOD(fd, st.st_mode);
#endif
    }
    return result;
}

/**
 *  Currently not exposed to the outside world.
 */

static int
file_descriptor_open (const std::string & path)
{
    int result { -1 };
    if (! path.empty())
    {
        const char * fname { CSTR(path) };
#if defined PLATFORM_WINDOWS
        int oflags { _O_RDWR | _O_CREAT };
        int shflag { _SH_DENYNO };          /* allow R/W sharing; ok to do? */
        int pmode { _S_IREAD | _S_IWRITE };
        (void) S_OPEN(&result, fname, oflags, shflag, pmode);
#else
        int oflags { O_RDWR | O_CREAT };
        int pmode { 0660 };
        result = S_OPEN(fname, oflags, pmode);
#endif
        if (result == (-1))
            util::error_message("Could not open file descriptor", path);
    }
    return result;
}

bool
file_touch (const std::string & path)
{
    int fd { file_descriptor_open(path) };
    bool result { fd >= 0 };
    if (result)
        S_CLOSE(fd);

    return result;
}

/**
 *  Must check if path is an existing path or use a try-catch.
 */

std::string
file_canonical_path (const std::string & path)
{
    std::string result;
    std::filesystem::path fspath(path);         /* format fmt = auto_format */
    try
    {
        [[ maybe_unused ]]
        auto canon = std::filesystem::canonical(fspath);
        result = fspath.string();
    }
    catch (const std::exception & exc)
    {
        std::string msg {"Canonical path for " + path + "threw exception" };
        std::string err { exc.what() };
        util::error_message(msg, path);
    }
    return result;
}

/**
 *  Expands a path.
 *
 *  Note in the regex expression that '(R"( ... )")' is the raw string
 *  literal that allows using a single backslash for regex escapes such
 *  as \d and \s.
 *
 *  Also note that std::smatch is defined as:
 *
 *          std::match_results<std::string::const_iterator>
 */

std::string
file_path_expand (const std::string & inpath)
{
    static const std::regex s_var_regex                 /* what is R"? Raw! */
    {
         (R"(\$([A-Za-z_][A-Za-z0-9_]*|\{[A-Za-z_][A-Za-z0-9_]*\}))")
    };
    std::string result { false };
    if (! inpath.empty())
    {
        std::string outpath { inpath };
        if (outpath[0] == '~')                          /* tilde expansion  */
        {
            if (outpath.length() == 1)
                return user_home();

            if (outpath[1] == '/')                      /* "~/" at start    */
                outpath.replace(0, 1, user_home());

            /*
             * We can't handle ~roger, so just leave him be. Also see the
             * normalize_path() function.
             */
        }

        /*
         * Now do $VAR or ${VAR} substitution, since wordexp isn't
         * reliable.
         */

        std::smatch m;
        while (std::regex_search(outpath, m, s_var_regex))
        {
            std::string var = m[1].str();               /* "$FOO"/"${FOO}"  */
            if (var[0] == '{')
                var = var.substr(1, var.size() - 2);    /* make it "$FOO"   */

            std::string val { util::get_env(var) };
            outpath.replace(m.position(0), m.length(0), val /* ? val : "" */ );
        }
        result = file_canonical_path(outpath);          /* canonicalize     */
    }
    return result;
}

/*
 * NSM functions replaced by the already-implemented file functions above,
 * with return parameters slight different in some cases.
 *
 *      unsigned long size()                    size_t file_size()
 *      int exists()                            bool file_exists()
 *
 *  Some NSM functions in the file module are now in our strfunctions
 *  module.
 *
 *      char * simple_hash()
 *
 *  NSM file functions that are unused and not ported.
 *
 *      int backwards_fgetc()
 *      char * backwards_afgets()
 *      fsblkcnt_t free_space()
 *      fsblkcnt_t total_space()
 *      int percent_used()
 *      void write_line()
 *      char * read_line()
 */

#if defined PLATFORM_UNIX

/**
 *  Gets the name of the run-time directory, and verifies its existence,
 *  but does not create the sub-directory. See the explanation for
 *  make_xdg_runtime_directory() below.
 *
 *  One or two additional optional subdirectories can be provided.
 *  They are appended to "/run/user/1000". Examples would be
 *  "/run/user/1000/nsm" and "/run/user/1000/nsm/d".
 */

std::string
get_xdg_runtime_directory
(
    const std::string & sub1,
    const std::string & sub2
)
{
    std::string result;
    char * env { std::getenv("XDG_RUNTIME_DIR") };
    if (not_nullptr(env))
        result = env;

    if (result.empty())                             /* env var is not set   */
    {
        uid_t uid_for_rundir { geteuid() };
        result = util::string_asprintf
        (
            "/run/user/%d/", uid_for_rundir
        );
        util::warn_message
        (
            "$XDG_RUNTIME_DIR not set; falling back to", result
        );
    }
    if (! util::file_exists(result))
    {
        int ec { errno };
        util::error_printf
        (
            "Failed to access FHS run-dir directory %s with error: %s",
            V(result), std::strerror(ec)
        );
        result.clear();
    }
    if (! util::file_is_directory(result))
    {
        util::error_message
        (
            "FHS run-dir is not a directory", result
        );
        result.clear();
    }
    if (! result.empty())
    {
        if (! sub1.empty())
            result = filename_concatenate(result, sub1);

        if (! sub2.empty())
            result = filename_concatenate(result, sub2);
    }
    if (! result.empty())
        util::info_message("Run-time/lock directory", result);

    return result;
}

/**
 *  Get the XDG runtime directory (e.g. for lockfiles). See
 *
 * https://specifications.freedesktop.org/basedir-spec/basedir-spec-latest.html
 *
 *  Unlike $XDG_DATA_HOME, the runtime environment variable must be set,
 *  usually to "/run/user/<id>/".
 *
 *  If the system is not XDG compliant (var not set) we fall back to
 *  "/run/user/<id> directly. This is in accordance with
 *
 * https://en.wikipedia.org/wiki/Filesystem_Hierarchy_Standard 3.0
 *
 *  Adapted from get_xdg_runtime_lock_directory() from the original
 *  NSM daemon project.
 *
 * \param subdirectory
 *      An optional sub-directory to append to the path. The default
 *      value is the empty string.
 *
 * \return
 *      Returns the value of the environment variable plus the appended
 *      sub-directory, or an empty string if the directory does not exist.
 *
 *      TODO: adapt for Windows. For now, just return an empty directory
 *            name.
 *
 *      On Windows, there is no official XDG Base Directory specification.
 *      However, when applications or libraries (like adrg/xdg) port the
 *      XDG standard to Windows, XDG_RUNTIME_DIR generally defaults to
 *      the user's temporary directory:
 *
 *      Default Path: %USERPROFILE%\AppData\Local\Temp (or %TEMP%)
 *      Alternative Path: Sometimes mapped to %LOCALAPPDATA%\xdg.runtime
 *      depending on the specific application or framework.
 *
 *  NOTE: compare to nsm::make_xdg_runtime_lock_directory()
 */

std::string
make_xdg_runtime_directory (const std::string & subdirectory)
{
    std::string result { get_xdg_runtime_directory(subdirectory) };
    if (! result.empty())
    {
        if (! util::make_directory_path(result, 0771))
        {
            int ec { errno };
            util::error_printf
            (
                "Failed to create run-time directory %s with error: %s",
                V(result), std::strerror(ec)
            );
            result.clear();
        }
    }
    if (! result.empty())
        util::info_message("Run-time (lock) directory", result);

    return result;
}

#else

/*
 * #error make_xdg_runtime_directory() is only for Linux at present
 */

std::string
get_xdg_runtime_directory
(
    const std::string & sub1,
    const std::string & sub2
)
{
    std::string result;
    char * env { std::getenv("XDG_RUNTIME_DIR") };
    if (not_nullptr(env))
        result = env;

    if (result.empty())                             /* env var is not set   */
    {
        /*
         * TODO TODO
         * int uid_for_rundir { 0 };
         */

        result = util::string_asprintf
        (
            "USERPROFILE\\AppData\\Localr\\0/"      /* , uid_for_rundir     */
        );
        util::warn_message
        (
            "$XDG_RUNTIME_DIR not set; falling back to", result
        );
    }
    if (! util::file_exists(result))
    {
        int ec { errno };
        util::error_printf
        (
            "Failed to access FHS run-dir directory %s with error: %s",
            V(result), std::strerror(ec)
        );
        result.clear();
    }
    if (! util::file_is_directory(result))
    {
        util::error_message
        (
            "FHS run-dir is not a directory", result
        );
        result.clear();
    }
    if (! result.empty())
    {
        if (! sub1.empty())
            result = filename_concatenate(result, sub1);

        if (! sub2.empty())
            result = filename_concatenate(result, sub2);
    }
    if (! result.empty())
        util::info_message("Run-time/lock directory", result);

    return result;
}

std::string
make_xdg_runtime_directory (const std::string & subdirectory)
{
    std::string result { get_xdg_runtime_directory(subdirectory) };
    if (! result.empty())
    {
        if (! util::make_directory_path(result, 0771))
        {
            int ec { errno };
            util::error_printf
            (
                "Failed to create run-time directory %s with error: %s",
                V(result), std::strerror(ec)
            );
            result.clear();
        }
    }
    if (! result.empty())
        util::info_message("Run-time (lock) directory", result);

    return result;
}

#endif      // defined PLATFORM_UNIX

}           // namespace util

/*
 * filefunctions.cpp
 *
 * vim: sw=4 ts=4 wm=4 et ft=cpp
 */
