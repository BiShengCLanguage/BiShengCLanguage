set(LLVM_LINK_COMPONENTS
  FrontendHLSL
  FrontendOpenMP
  MC
  MCParser
  Support
  TargetParser
  )

if (ENABLE_BSC)
  # BSC: only part of the build when BSC is enabled.
  set(BSC_SOURCES
    BSC/ParseDeclBSC.cpp
    BSC/ParseExprBSC.cpp
    BSC/ParseStmtBSC.cpp
    )
endif()

add_clang_library(clangParse
  ${BSC_SOURCES}
  ParseAST.cpp
  ParseCXXInlineMethods.cpp
  ParseDecl.cpp
  ParseDeclCXX.cpp
  ParseExpr.cpp
  ParseExprCXX.cpp
  ParseHLSL.cpp
  ParseHLSLRootSignature.cpp
  ParseInit.cpp
  ParseObjc.cpp
  ParseOpenMP.cpp
  ParsePragma.cpp
  ParseStmt.cpp
  ParseStmtAsm.cpp
  ParseTemplate.cpp
  ParseTentative.cpp
  Parser.cpp
  ParseOpenACC.cpp

  LINK_LIBS
  clangAST
  clangBasic
  clangLex
  clangSema

  DEPENDS
  omp_gen
  ClangDriverOptions
  )
