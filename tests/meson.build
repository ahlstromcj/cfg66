#*****************************************************************************
# meson.build (cfg66/tests)
#-----------------------------------------------------------------------------
##
# \file        tests/meson.build
# \library     cfg66
# \author      Chris Ahlstrom
# \date        2022-06-22
# \updates     2026-12-12
# \license     $XPC_SUITE_GPL_LICENSE$
#
#  This file is part of the "cfg66" library. See the top-level meson.build
#  file for license information.
#
#-----------------------------------------------------------------------------

bytevector_test_exe = executable(
   'bytevector_test',
   sources : [ 'bytevector_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

cliparser_test_c_exe = executable(
   'cliparser_test_c',
   sources : [ 'cliparser_test_c.c' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

#-----------------------------------------------------------------------------
# -fno-inline-functions does not work; does not even show up in make.log.
#-----------------------------------------------------------------------------

cliparser_test_exe = executable(
   'cliparser_test',
   sources : [ 'cliparser_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ],
   cpp_args : [ '-DDEBUG', '-fno-inline-functions' ]
   )

session_cfg_test_exe = executable(
   'session_cfg_test',
   sources :  [ 'session_cfg_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

history_test_exe = executable(
   'history_test',
   sources :  [ 'history_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

manager_test_exe = executable(
   'manager_test',
   sources : [ 'manager_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

options_test_exe = executable(
   'options_test',
   sources :  [ 'options_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

ini_test_exe = executable(
   'ini_test',
   sources : [ 'ini_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

ini_set_test_exe = executable(
   'ini_set_test',
   sources : [ 'ini_set_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

util_test_exe = executable(
   'util_test',
   sources : [ 'util_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

filewalker_test_exe = executable(
   'filewalker_test',
   sources : [ 'filewalker_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

if os_unix

   ftswalker_test_exe = executable(
      'ftswalker_test',
      sources : [ 'ftswalker_test.cpp' ],
      dependencies : [ libcfg66_dep, liblib66_library_dep ]
      )

endif

searchpath_test_exe = executable(
   'searchpath_test',
   sources : [ 'searchpath_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

file_comparison_test_exe = executable(
   'filecomparison_test',
   sources : [ 'filecomparison_test.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

xdg_tests_exe = executable(
   'xdg_tests',
   sources : [ 'xdg_tests.cpp' ],
   dependencies : [ libcfg66_dep, liblib66_library_dep ]
   )

test('C++ ByteVector Test', bytevector_test_exe)
test('C Parser Test', cliparser_test_c_exe)
test('C++ Parser Test', cliparser_test_exe)
test('C++ History Test', history_test_exe)
test('C++ Manager Test', manager_test_exe)
test('C++ Options Test', options_test_exe)
test('C++ INI Test', ini_test_exe)
test('C++ INI Set/Map Test', ini_set_test_exe)
test('C++ Util Test', util_test_exe)
test('C++ File Walker Test', filewalker_test_exe)
test('C++ Search Path Test', searchpath_test_exe)

if os_unix
   test('C++ FTS Walker Test', ftswalker_test_exe)
endif

test('C++ File Comparison Test', file_comparison_test_exe)
test('C++ XDG Tests', xdg_tests_exe)
   
#****************************************************************************
# meson.build (cfg66/tests)
#----------------------------------------------------------------------------
# vim: ts=3 sw=3 ft=meson
#----------------------------------------------------------------------------
