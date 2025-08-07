find_package(Doxygen)

if(DOXYGEN_FOUND)
  doxygen_add_docs(
    rtcu-docs
    ${PROJECT_SOURCE_DIR}/include
    COMMENT "Generating API documentation with Doxygen"
  )
endif()
