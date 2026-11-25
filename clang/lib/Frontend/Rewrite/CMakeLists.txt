set(LLVM_LINK_COMPONENTS
  Support
  )

if (ENABLE_BSC)
  # BSC: only part of the build when BSC is enabled.
  set(BSC_SOURCES RewriteBSC.cpp)
else()
  # BSC: LLVM requires every source file to be listed by some target.
  set(LLVM_OPTIONAL_SOURCES RewriteBSC.cpp)
endif()

add_clang_library(clangRewriteFrontend
  ${BSC_SOURCES}
  FixItRewriter.cpp
  FrontendActions.cpp
  HTMLPrint.cpp
  InclusionRewriter.cpp
  RewriteMacros.cpp
  RewriteModernObjC.cpp
  RewriteObjC.cpp
  RewriteTest.cpp

  LINK_LIBS
  clangAST
  clangBasic
  clangEdit
  clangFrontend
  clangLex
  clangRewrite
  clangSerialization

  DEPENDS
  omp_gen
  )
