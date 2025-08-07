if(NOT "$ENV{TOPS_PATH}" STREQUAL "")
  set(TOPS_PATH $ENV{TOPS_PATH}
    CACHE INTERNAL "Copied from environment variable.")
  set(TOPS_PATH_FOUND true)
endif()

if(TOPS_PATH_FOUND)
  return()
endif()

message("Try finding TOPS_PATH.")
find_path(TOPS_PATH bin/topscc
  /opt/tops/
  /usr/local/
  ~/topscc/build/x86_64-linux-debug/
  ~/topscc/build/x86_64-linux-release/)

if(TOPS_PATH)
  set(TOPS_PATH_FOUND true)
else()
  message(FATAL_ERROR "Not found TOPS_PATH!!!")
endif()
