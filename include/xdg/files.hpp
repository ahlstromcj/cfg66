#if ! defined CFG66_XDG_FILES_HPP
#define CFG66_XDG_FILES_HPP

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
 * \file          files.hpp
 *
 *    This module refactors nsmd application code to replace C code with
 *    C++ code.
 *
 * \library       files application
 * \author        Chris Ahlstrom and other authors; see documentation
 * \date          2026-12-11
 * \updates       2026-12-17
 * \version       $Revision$
 * \license       GNU GPL v2 or above
 *
 *   Declares functions and data items for working with port names, random
 *   numbers, various NSM  and other files and directories, and parsing.
 */

#include <string>                       /* std::string<>                    */

namespace xdg
{

/*---------------------------------------------------------------------------
 * Free functions in the xdg namespace.
 *--------------------------------------------------------------------------*/

extern bool mkpath (const std::string & path, bool createfinaldir = true);
extern std::string get_lock_file_name
(
    const std::string & lockdirectory,
    const std::string & sessionname,
    const std::string & absolutesessionpath
);
extern bool write_lock_file
(
    const std::string & filename,
    const std::string & session_path,
    const std::string & serverurl = ""
);
extern bool delete_lock_file (const std::string & filename);
extern std::string get_xdg_runtime_directory
(
    const std::string & sub1 = "",
    const std::string & sub2 = ""
);
extern bool remove_xdg_run_time_directory (const std::string & sessname);
extern std::string make_xdg_runtime_directory (const std::string & sub = "");
extern bool make_xdg_runtime_lock_directory
(
    std::string & lockfiledir,
    const std::string & sessname
);
extern std::string get_daemon_pid_file (const std::string & sessname);
extern std::string lookup_active_url
(
    const std::string & sessname,
    const std::string & sesssubdir = "",
    const std::string & urltarget  = ""
);
extern bool make_daemon_directory
(
    std::string & outdirectory,
    const std::string & directory
);
extern bool make_local_session_root
(
    std::string & outdirectory,
    const std::string & sessname,
    const std::string & rootbase = ""
);

}           // namespace xdg

#endif      // defined CFG66_XDG_FILES_HPP

/*
 * files.hpp
 *
 * vim: sw=4 ts=4 wm=4 et ft=cpp
 */
