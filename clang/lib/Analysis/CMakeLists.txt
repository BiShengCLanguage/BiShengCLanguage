set(LLVM_LINK_COMPONENTS
  FrontendOpenMP
  Support
  )

if (ENABLE_BSC)
  # BSC: only part of the build when BSC is enabled.
  set(BSC_SOURCES
    BSC/BSCBorrowChecker.cpp
    BSC/BSCIR.cpp
    BSC/BSCIRBuilder.cpp
    BSC/BSCIRDump.cpp
    BSC/BSCIRInitAnalysis.cpp
    BSC/BSCNullabilityCheck.cpp
    BSC/BSCNullCheckInfo.cpp
    BSC/BSCPlace.cpp
    BSC/BSCOwnership.cpp
    BSC/BSCOwnershipArrayLoopClassification.cpp
    )
endif()

add_clang_library(clangAnalysis
  ${BSC_SOURCES}
  AnalysisDeclContext.cpp
  BodyFarm.cpp
  CalledOnceCheck.cpp
  CFG.cpp
  CFGReachabilityAnalysis.cpp
  CFGStmtMap.cpp
  CallGraph.cpp
  CloneDetection.cpp
  CocoaConventions.cpp
  ConstructionContext.cpp
  Consumed.cpp
  CodeInjector.cpp
  Dominators.cpp
  ExprMutationAnalyzer.cpp
  FixitUtil.cpp
  IntervalPartition.cpp
  IssueHash.cpp
  LifetimeSafety.cpp
  LiveVariables.cpp
  MacroExpansionContext.cpp
  ObjCNoReturn.cpp
  PathDiagnostic.cpp
  PostOrderCFGView.cpp
  ProgramPoint.cpp
  ReachableCode.cpp
  RetainSummaryManager.cpp
  ThreadSafety.cpp
  ThreadSafetyCommon.cpp
  ThreadSafetyLogical.cpp
  ThreadSafetyTIL.cpp
  UninitializedValues.cpp
  UnsafeBufferUsage.cpp

  LINK_LIBS
  clangAST
  clangASTMatchers
  clangBasic
  clangLex

  DEPENDS
  omp_gen
  ClangDriverOptions
  )

add_subdirectory(plugins)
add_subdirectory(FlowSensitive)
