if(NOT OX_NM)
  message(FATAL_ERROR "OX_NM is not set")
endif()
if(NOT OX_OBJECTS)
  message(FATAL_ERROR "OX_OBJECTS is empty")
endif()
if(NOT OX_ALLOWED)
  message(FATAL_ERROR "OX_ALLOWED is not set")
endif()

set(forbidden
  malloc calloc realloc free reallocarray
  aligned_alloc posix_memalign memalign valloc pvalloc
  free_sized free_aligned_sized
  strdup strndup _strdup
  _aligned_malloc _aligned_realloc _aligned_recalloc _aligned_free
  _aligned_offset_malloc _recalloc _expand)
list(JOIN forbidden "|" forbidden_pattern)

string(REPLACE "|" ";" objects "${OX_OBJECTS}")
set(allowed_count 0)
set(checked_count 0)
set(violations "")
foreach(object IN LISTS objects)
  get_filename_component(object_name "${object}" NAME)
  if(object_name MATCHES "${OX_ALLOWED}")
    math(EXPR allowed_count "${allowed_count} + 1")
    continue()
  endif()
  execute_process(
    COMMAND "${OX_NM}" -u "${object}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "${OX_NM} failed on ${object}: ${error}")
  endif()
  math(EXPR checked_count "${checked_count} + 1")
  string(REPLACE "\n" ";" lines "${output}")
  foreach(line IN LISTS lines)
    string(STRIP "${line}" line)
    if(line STREQUAL "")
      continue()
    endif()
    string(REGEX REPLACE "^.*[ \t]" "" symbol "${line}")
    if(symbol MATCHES "^(__imp_)?_?(${forbidden_pattern})$")
      list(APPEND violations "${object_name}: ${symbol}")
    endif()
  endforeach()
endforeach()

if(NOT allowed_count EQUAL 1)
  message(FATAL_ERROR "expected one object that matches ${OX_ALLOWED}, found ${allowed_count}")
endif()
if(checked_count EQUAL 0)
  message(FATAL_ERROR "no objects to check")
endif()
if(violations)
  list(JOIN violations "\n  " text)
  message(FATAL_ERROR "C library allocation outside the heap allocator:\n  ${text}")
endif()
message(STATUS "${checked_count} objects call no C library allocation")
