include_guard(GLOBAL)
include(CheckCSourceCompiles)
include(CheckCXXSourceCompiles)
include(CMakePushCheckState)

function(_check_attr_retain_for_lang lang compiler_id cache_var)
  set(_retain_test_src "
    __attribute__((retain, used, section(\"retain_test\")))
    static const int retained_sym = 42;
    int main(void) { return 0; }
  ")

  cmake_push_check_state()
  if(compiler_id MATCHES "GNU|Clang")
    string(APPEND CMAKE_REQUIRED_FLAGS " -Werror=attributes")
    if(UNIX AND NOT APPLE)
      list(APPEND CMAKE_REQUIRED_LINK_OPTIONS "-Wl,--gc-sections")
    endif()
  endif()

  if(lang STREQUAL "C")
    check_c_source_compiles("${_retain_test_src}" "${cache_var}")
  elseif(lang STREQUAL "CXX")
    check_cxx_source_compiles("${_retain_test_src}" "${cache_var}")
  else()
    message(FATAL_ERROR "_check_attr_retain_for_lang: unsupported language '${lang}'")
  endif()
  cmake_pop_check_state()
endfunction()

# check_attr_retain(<out_var> [<missing_var>])
#
# Checks that both the C and C++ toolchains support __attribute__((retain))
# (SHF_GNU_RETAIN). Sets <out_var> to TRUE/FALSE in the caller's scope, and
# optionally writes a comma-separated diagnostic summary to <missing_var>.
# Preserves all CMAKE_REQUIRED_* check state variables in the caller's scope.
function(check_attr_retain out_var)
  _check_attr_retain_for_lang(C "${CMAKE_C_COMPILER_ID}" HAVE_C_ATTR_RETAIN)
  _check_attr_retain_for_lang(CXX "${CMAKE_CXX_COMPILER_ID}" HAVE_CXX_ATTR_RETAIN)

  set(_missing "")
  if(NOT HAVE_C_ATTR_RETAIN)
    list(APPEND _missing "C (${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION})")
  endif()
  if(NOT HAVE_CXX_ATTR_RETAIN)
    list(APPEND _missing "C++ (${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION})")
  endif()
  string(JOIN ", " _missing_str ${_missing})

  if(HAVE_C_ATTR_RETAIN AND HAVE_CXX_ATTR_RETAIN)
    set(${out_var} TRUE PARENT_SCOPE)
  else()
    set(${out_var} FALSE PARENT_SCOPE)
  endif()

  if(ARGC GREATER 1)
    set(${ARGV1} "${_missing_str}" PARENT_SCOPE)
  endif()
endfunction()
