# Copyright (c) 2026, Myriota Pty Ltd, All Rights Reserved
#
# Generated from lib_build_env.cmake.in. Records the Zephyr and NCS versions and commits the
# HyperPulse library was built with, and warns when the including application's SDK differs.
#
# Include this file from the application's CMake after find_package(Zephyr):
# include(<path>/hyperpulse_lib_build_env.cmake)

include_guard(GLOBAL)

set(HYPERPULSE_LIB_ZEPHYR_VERSION "4.2.99")
set(HYPERPULSE_LIB_ZEPHYR_COMMIT "a57ad913cf4e")
set(HYPERPULSE_LIB_NCS_VERSION "3.2.0")
set(HYPERPULSE_LIB_NCS_COMMIT "5dcc6bd39b0f")

# Return the short commit of the git repository in DIR, as NCS writes it to zephyr_commit.h and
# ncs_commit.h. Return an empty string if git or the repository is not available, for example in an
# SDK installed without git.
function(_hyperpulse_lib_build_env_git_commit DIR OUT_VAR)
  set(commit "")
  find_package(Git QUIET)
  if(GIT_FOUND AND IS_DIRECTORY "${DIR}")
    execute_process(
      COMMAND ${GIT_EXECUTABLE} rev-parse --short=12 HEAD
      WORKING_DIRECTORY ${DIR}
      OUTPUT_VARIABLE commit
      OUTPUT_STRIP_TRAILING_WHITESPACE
      RESULT_VARIABLE result
      ERROR_QUIET)
    if(NOT result EQUAL 0)
      set(commit "")
    endif()
  endif()
  set(${OUT_VAR}
      "${commit}"
      PARENT_SCOPE)
endfunction()

# Log a warning if the application's version or commit for one SDK differs from the library's. An
# empty commit on either side means the commit is not known, and only the version is compared.
function(_hyperpulse_lib_build_env_compare NAME LIB_VERSION LIB_COMMIT APP_VERSION APP_COMMIT)
  set(mismatch FALSE)
  if(NOT "${LIB_VERSION}" VERSION_EQUAL "${APP_VERSION}")
    set(mismatch TRUE)
  endif()
  if(LIB_COMMIT
     AND APP_COMMIT
     AND NOT LIB_COMMIT STREQUAL APP_COMMIT)
    set(mismatch TRUE)
  endif()
  if(mismatch)
    message(WARNING "HyperPulse library ${NAME} version/commit mismatch: library built with "
                    "v${LIB_VERSION}-${LIB_COMMIT}, application uses v${APP_VERSION}-${APP_COMMIT}")
  endif()
endfunction()

_hyperpulse_lib_build_env_git_commit("${ZEPHYR_BASE}" _hyperpulse_app_zephyr_commit)
_hyperpulse_lib_build_env_git_commit("${ZEPHYR_NRF_MODULE_DIR}" _hyperpulse_app_ncs_commit)
_hyperpulse_lib_build_env_compare(
  "Zephyr" "${HYPERPULSE_LIB_ZEPHYR_VERSION}" "${HYPERPULSE_LIB_ZEPHYR_COMMIT}"
  "${KERNEL_VERSION_STRING}" "${_hyperpulse_app_zephyr_commit}")
_hyperpulse_lib_build_env_compare(
  "NCS" "${HYPERPULSE_LIB_NCS_VERSION}" "${HYPERPULSE_LIB_NCS_COMMIT}" "${NCS_VERSION}"
  "${_hyperpulse_app_ncs_commit}")
