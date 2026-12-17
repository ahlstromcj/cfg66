/*
 * Copyright (C) 2008-2020 Jonathan Moore Liles (as "Non-Session-Manager")
 * Copyright (C) 2020- Nils Hilbricht
 *
 * This file is part of New-Session-Manager
 *
 * New-Session-Manager is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * New-Session-Manager is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with New-Session-Manager. If not, see <https://www.gnu.org/licenses/>
 */

/**
 * \file          files.cpp
 *
 *    This module helps to refactor nsmd application code to replace C code
 *    with C++ code.
 *
 * \library       nsm helper files
 * \author        Chris Ahlstrom and other authors; see documentation
 * \date          2026-12-11
 * \updates       2026-12-17
 * \version       $Revision$
 * \license       GNU GPL v2 or above
 *
 *   This module contains functions extracted from the various NSM
 *   programs (and other) and placed here for re-use and to enhance the
 *   readability of the program code.
 */

#include <cerrno>                       /* #include <errno.h>               */
#include <cstring>                      /* std::strerror()                  */
#include <cstdlib>                      /* std::getenv()                    */
#include <unistd.h>                     /* getpid()                         */

#include "util/filefunctions.hpp"       /* cfg66: util::file functions      */
#include "util/ftswalker.hpp"           /* cfg66: util::ftswalker class     */
#include "util/msgfunctions.hpp"        /* cfg66: util::string_asprintf()   */
#include "util/strfunctions.hpp"        /* cfg66: util::simple_hash()       */
#include "xdg/files.hpp"                /* functions in this module         */

namespace xdg
{

/**
 *  This function creates a path, optionally including the last
 *  sub-directory in the path.
 *
 *  Use util::make_directory_path(p, 0711). It does not need to find
 *  and make each subdirectory here.
 *
 * \param path
 *      The full path-name to be created.
 *
 * \param createfinaldir
 *      If false, the last sub-directory is not included in the path.
 *      The default is true.
 *
 * \return
 *      Returns true if the directory could be created.
 */

bool
mkpath (const std::string & path, bool createfinaldir)
{
    bool result { false };
    if (createfinaldir)                     /* create everything            */
    {
        result = util::make_directory_path(path, 0711);
    }
    else
    {
        auto endpos { path.find_last_of("/") };
        if (endpos < path.length())
        {
            std::string shortpath { path.substr(0, endpos) };
            result = util::make_directory_path(shortpath, 0711);
        }
    }
    return result;
}

/*
 *  To avoid collisions of two simple session names under either different
 *  sub-directories or even different session roots, we use a hash.
 *
 * \param lockdirectory
 *      Use s_lockfile_directory for this parameter in nsmd.
 *
 * \param sessionname
 *      Use s_session_name for this parameter in nsmd.
 *
 * \param absolutesessionpath
 *      Use s_session_path for this parameter in nsmd.
 *
 */

std::string
get_lock_file_name
(
    const std::string & lockdirectory,
    const std::string & sessionname,
    const std::string & absolutesessionpath
)
{
    std::string sessionhash { util::simple_hash(absolutesessionpath) };
    std::string sessionlock
    {
        util::string_asprintf
        (
            "%s/%s%s", V(lockdirectory), V(sessionname), V(sessionhash)
        )
    };
    return sessionlock;
}

/*
 *  Not a GNU lockfile, which features were never used by nsmd anyway,
 *  but simply a file with information about the loaded session.
 *
 *  For this new version of the code, util::file_write_string()
 *  used, which prepends the file-name and date-time, then *appends*
 *  the string to the file.
 *
 * \param filename
 *      Provides the lock-file name, obtained from get_lock_file_name().
 *
 * \param sessionpath
 *      Provides the session path, e.g. s_session_path in nsmd.
 *
 * \param serverurl
 *      Provides the OSC server URL, e.g. s_osc_server->url().
 *
 * \return
 *      Returns true if the lock-file could be written.
 */

bool
write_lock_file
(
    const std::string & filename,
    const std::string & sessionpath,
    const std::string & serverurl
)
{
    std::string lockdata
    {
        util::string_asprintf
        (
            "%s\n%s\n%d\n", V(sessionpath), V(serverurl), int(getpid())
        )
    };
    bool result { util::file_write_string(filename, lockdata) };
    if (result)
    {
        util::file_message("Created lock file", filename);
    }
    else
    {
        int ec { errno };
        util::error_printf
        (
            "Failed to write lock file %s; error: %s",
            V(filename), std::strerror(ec)
        );
    }
    return result;
}

/**
 *  Deletes the given lock-file. This is used in close_session() and
 *  load_session_file.
 *
 *  Do we need boolean return value?
 *
 * \param filename
 *      The name of the lock-file as obtained by get_lock_file_name().
 */

bool
delete_lock_file (const std::string & filename)
{
    bool result { util::file_delete(filename) };
    if (result)
    {
        util::file_message("Deleted lock file", filename);
    }
    else
    {
        int ec { errno };
        util::error_printf
        (
            "Failed to delete lock file %s; error: %s",
            V(filename), std::strerror(ec)
        );
    }
    return result;
}

/**
 *  Get the XDG runtime directory for lockfiles. See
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
 * getuid(2) man page:
 *
 *  "These functions are always successful and never modify errno."
 *
 *  We call it in case the user was changed for this process. Usually 1000,
 *  for the first user.
 *
 * \param [out] lockfiledir
 *      Provides the lock-file subdirectory, such as "nsm".
 *
 * \param sessname
 *      Provides the name of the session, such as "NSM Sessions" or
 *      "nsm".
 *
 * \return
 *      Returns true if the directory could be created/accessed.
 *
 *  Note: compare this function to util::make_xdg_runtime_directory().
 */

bool
make_xdg_runtime_lock_directory
(
    std::string & lockfiledir,
    const std::string & sessname
)
{
    std::string dirtemp { get_xdg_runtime_directory(sessname) };
    bool result { ! dirtemp.empty() };
    if (result)
    {
        result = util::make_directory_path(dirtemp, 0771);
        if (result)
        {
            /*
             * Might be redundant.
             *
             * util::info_message("Directory for lock-files", dirtemp);
             */

            lockfiledir = dirtemp;
        }
        else
        {
            int ec { errno };
            util::error_printf
            (
                "Failed to create lock file directory %s with error: %s",
                V(dirtemp), std::strerror(ec)
            );
        }
    }
    return result;
}

/**
 *  Get the daemon directory plus the PID file. This is useful in reading
 *  the PID file.
 */

std::string
get_daemon_pid_file (const std::string & sessname)
{
    std::string result;
    std::string daemondir { get_xdg_runtime_directory(sessname, "d") };
    if (! daemondir.empty())
    {
        result = util::string_asprintf
        (
            "%s/%d", V(daemondir), getpid()
        );
        util::info_message("Daemon file", daemondir);
    }
    else
        util::error_message("Could not get a daemon file-name");

    return result;
}

/**
 *  This function tries to look up /run/user/<id>/nsm directory.
 *
 *  The first file is like "/run/user/1000/nsm/seq0", where "seq" is
 *  the name of an NSM section.  It has contents like the following:
 *
 *      /home/user/.local/share/nsm/seq
 *      osc.udp://mlsleno:16133/
 *      37739
 *
 *  The second file is "/run/user/1000/nsm/d/37739. It's contents:
 *
 *      osc.udp://mlsleno:16133/
 *
 *  Thus, an easy way to hook to the first daemon we find is to
 *  look for that second file and read it.
 *
 *      lookup_active_nsmd_url ()
 *      xdg::get_xdg_runtime_directory("nsm", "d");
 */

std::string
lookup_active_url
(
    const std::string & sessname,
    const std::string & sesssubdir,
    const std::string & urltarget
)
{
    std::string result;
    std::string runtimedir
    {
        xdg::get_xdg_runtime_directory(sessname, sesssubdir)
    };
    if (! runtimedir.empty())
    {
        util::ftswalker walker(runtimedir);
        lib66::tokenization files;
        if (walker.find_regular_files(files))
        {
            std::string f0 = files[0];
            lib66::tokenization lines;
            if (util::file_read_lines(f0, lines))
            {
                f0 = lines[0];
                if (util::strncompare(urltarget, f0))
                    result = f0;
            }
        }
    }
    return result;
}

/**
 *  Creates another sub-directory for daemons ".../nsm/d/" where each
 *  daemon has a port number file.  The actual daemon file will be written
 *  by the application after announcing the session URL.
 *
 * \param [out] daemonfile
 *      Holds the name of the full path to the daemon file. The first
 *      part of the path, "..../d" is created. Then the PID is
 *      appended and returned in this parameter. In nsmd, the is the
 *      s_daemon_file value.
 *
 * \param directory
 *      This is the lock-file directory, usually s_lockfile_directory for
 *      NSM.
 *
 * \return
 *      Returns true if the creation of the daemon-file "..../d"
 *      was successful.
 */

bool
make_daemon_directory
(
    std::string & daemonfile,
    const std::string & directory
)
{
    std::string daemondirectory
    {
        util::string_asprintf("%s/d", V(directory))
    };
    bool result { util::make_directory_path(daemondirectory, 0771) };
    if (result)
    {
        daemonfile = util::string_asprintf
        (
            "%s/%d", V(daemondirectory), getpid()
        );
        util::info_message("Daemon file", daemonfile);
    }
    else
    {
        util::error_printf
        (
            "Failed to create daemon file directory %s with error: %s",
            V(daemondirectory), std::strerror(errno)
        );
    }
    return result;
}

/*
 *  The user gave no specific session directory. We use the default.
 *  The default directory follows the XDG Basedir Specifications.
 *
 * https://specifications.freedesktop.org/basedir-spec/basedir-spec-latest.html
 *
 *  It is used by looking up environment variables. $XDG_DATA_HOME defines
 *  the base directory relative to which user-specific data files
 *  should be stored. If $XDG_DATA_HOME is either not set or empty,
 *  a default equal to "$HOME/.local/share" should be used.
 *
 * \param [out] outdirectory
 *      The session-root directory, e.g. s_session_root in nsmd.
 *
 * \param sessname
 *      Provides the name of the session, such as "NSM Sessions" or
 *      "nsm".
 *
 * \param rootbase
 *      Provides the base name for the session root directory.
 *      If empty, $XDG_DATA_HOME is tried. Note that $XDG_DATA_HOME
 *      is normally "$HOME/.local/share". It is where application-created
 *      data files go. It might be unset in some distibutions. If
 *      so, "$HOME/.local/share" is forced. So usually the default
 *      value of "" is sufficient.
 *
 *      Contrast that to $XDG_CONFIG_HOME, "$HOME/.config".
 *      That is where application configuration files go.
 *
 * \return
 *      Returns true if the directory could be created/accessed.
 */

bool
make_local_session_root
(
    std::string & outdirectory,
    const std::string & sessname,
    const std::string & rootbase
)
{
    bool result { true };
    std::string xdg_data_home;
    std::string dirtemp { rootbase };
    if (rootbase.empty())
    {
        char * env { std::getenv("XDG_DATA_HOME") };
        if (not_nullptr(env))
        {
            xdg_data_home = env;                    /* "$HOME/.local/share" */
        }
        else
        {
            char * home { std::getenv("HOME") };
            if (not_nullptr(home))
            {
                xdg_data_home = util::string_asprintf
                (
                    "%s/.local/share", home
                );
            }
            else
                result = false;
        }
        if (result)
            dirtemp = util::string_asprintf("%s/%s", xdg_data_home, sessname);
    }
    if (result)
    {
        if (util::file_exists(dirtemp))
        {
            // already there
        }
        else
            result = util::make_directory_path(dirtemp, 0771);

        if (result)
        {
            util::info_message("Local session root", dirtemp);
            outdirectory = dirtemp;
        }
        else
        {
            int ec = errno;
            util::error_printf
            (
                "Failed to create session directory %s with error: %s",
                result, std::strerror(ec)
            );
        }
    }
    return result;
}

/*
 * Functions moved from the util namespace to the xdg namespace.
 */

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
            result = util::filename_concatenate(result, sub1);

        if (! sub2.empty())
            result = util::filename_concatenate(result, sub2);
    }
    if (! result.empty())
        util::info_message("Run-time/lock directory", result);

    return result;
}

/**
 *  Clean out the run-time lock/daemon directory.
 *
 *  BEWARE!
 */

bool
remove_xdg_run_time_directory (const std::string & sessname)
{
    bool result = true;
    std::string runtimedir = get_xdg_runtime_directory(sessname);
    if (! runtimedir.empty())
    {
        result = util::fts_delete_directory(runtimedir);
        if (result)
            util::status_message("Deleted", runtimedir);
        else
            util::error_message("Failed to delete", runtimedir);
    }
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
 *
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
            result = util::filename_concatenate(result, sub1);

        if (! sub2.empty())
            result = util::filename_concatenate(result, sub2);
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

}           // namespace xdg

/*
 * files.cpp
 *
 * vim: sw=4 ts=4 wm=4 et ft=cpp
 */
