//===- BSCIRBuilder.cpp - AST to BSCIR lowering ---------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Recursive AST lowering into BSCIR. Creates blocks in encounter order and
// threads control flow directly from AST structure, then runs SimplifyCfg.
//
//===----------------------------------------------------------------------===//

#if ENABLE_BSC

#include "clang/Analysis/Analyses/BSC/BSCIRBuilder.h"
#include "clang/AST/Attr.h"
#include "clang/AST/BSC/ExprBSC.h"
#include "clang/AST/Expr.h"
#include "clang/AST/IgnoreExpr.h"
#include "clang/AST/Stmt.h"
#include "clang/Basic/DiagnosticSema.h"
#include "clang/Basic/TargetInfo.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/Support/raw_ostream.h"

using namespace clang;
using namespace clang::bscir;

//===----------------------------------------------------------------------===//
// Constructor
//===----------------------------------------------------------------------===//

BSCIRBuilder::BSCIRBuilder(ASTContext &Ctx, const FunctionDecl &FD)
    : Ctx(Ctx), FD(FD) {
  TheBody = std::make_unique<Body>();
  TheBody->SourceFD = &FD;
  TheBody->IsSafe = FD.isSafe();
}

//===----------------------------------------------------------------------===//
// Safe Zone Computation
//===----------------------------------------------------------------------===//

bool BSCIRBuilder::inSafeZone() const {
  return SafeZoneStack.empty() ? TheBody->IsSafe : SafeZoneStack.back();
}

std::optional<Place> BSCIRBuilder::addrOfOrigin(const Operand &Op) const {
  if (Op.K != Operand::Copy && Op.K != Operand::Move)
    return std::nullopt;
  auto It = AddrOfOrigins.find(Op.getPlace().Base);
  if (It == AddrOfOrigins.end())
    return std::nullopt;
  return It->second;
}

//===----------------------------------------------------------------------===//
// Block Management
//===----------------------------------------------------------------------===//

BasicBlockId BSCIRBuilder::createBlock() { return TheBody->addBlock(); }

void BSCIRBuilder::emitFallthrough(BasicBlockId Target) {
  if (TheBody->getBlock(CurrentBlock).Term.K == Terminator::Unreachable)
    setTerminator(Terminator::createGoto(Target, inSafeZone()));
}

BasicBlockId BSCIRBuilder::switchToBlock(BasicBlockId NewBlock) {
  BasicBlockId Old = CurrentBlock;
  CurrentBlock = NewBlock;
  return Old;
}

void BSCIRBuilder::emit(Statement S) {
  TheBody->getBlock(CurrentBlock).Statements.push_back(std::move(S));
}

void BSCIRBuilder::setTerminator(Terminator T) {
  TheBody->getBlock(CurrentBlock).Term = std::move(T);
}

//===----------------------------------------------------------------------===//
// Local Variable Management
//===----------------------------------------------------------------------===//

LocalId BSCIRBuilder::getOrCreateLocal(const VarDecl *VD) {
  auto It = VarMap.find(VD);
  if (It != VarMap.end())
    return It->second;

  LocalId Id = TheBody->addLocal(VD->getType(), VD, VD->getName(), false,
                                 VD->getLocation());
  VarMap[VD] = Id;
  return Id;
}

//===----------------------------------------------------------------------===//
// Lowering Helpers
//===----------------------------------------------------------------------===//

bool BSCIRBuilder::shouldMove(const Expr *E) const {
  QualType Ty = E->getType();
  if (Ty.isOwnedPointerOrOwnedStruct())
    return true;
  return Ty->isRecordType() &&
         Ty.isOrContainsOwned(BSCLookThrough::NoPointer);
}

// `_Unsafe(lvalue)` still denotes the place, only in another zone.
Place BSCIRBuilder::lowerToPlace(const Expr *E) {
  auto LeaveZones = llvm::make_scope_exit(
      [this, Depth = SafeZoneStack.size()] { SafeZoneStack.truncate(Depth); });
  auto EnterZoneAndIgnoreParens = [&](Expr *Cur) {
    if (const auto *PE = dyn_cast<ParenExpr>(Cur))
      if (PE->getSafeZoneSpec() != SZ_None)
        SafeZoneStack.push_back(PE->getSafeZoneSpec() == SZ_Safe);
    return IgnoreParensSingleStep(Cur);
  };
  E = IgnoreExprNodes(E, EnterZoneAndIgnoreParens,
                      IgnoreImplicitCastsExtraSingleStep);

  if (auto *DRE = dyn_cast<DeclRefExpr>(E)) {
    if (auto *VD = dyn_cast<VarDecl>(DRE->getDecl())) {
      LocalId Id = getOrCreateLocal(VD);
      return Place(Id, VD->getType(), DRE->getLocation());
    }
  }

  if (auto *ME = dyn_cast<MemberExpr>(E)) {
    if (auto *FD = dyn_cast<FieldDecl>(ME->getMemberDecl())) {
      Place Base = lowerToPlace(ME->getBase());
      if (ME->isArrow()) {
        Base = Base.project(ProjectionElem::createDeref(
            ME->getBase()->getType()->getPointeeType()),
            TheBody->getAllocator());
      }
      // Pass the member-access location so diagnostics point to the
      // leaf field (e.g. `y` in `a.y`), not the base (`a`).
      return Base.project(
          ProjectionElem::createField(FD->getFieldIndex(), FD, FD->getType()),
          TheBody->getAllocator(), ME->getMemberLoc());
    }
  }

  if (auto *UO = dyn_cast<UnaryOperator>(E)) {
    if (UO->getOpcode() == UO_Deref) {
      Place Base = lowerToPlace(UO->getSubExpr());
      return Base.project(
          ProjectionElem::createDeref(UO->getType()),
          TheBody->getAllocator(), UO->getOperatorLoc());
    }
  }

  if (auto *ASE = dyn_cast<ArraySubscriptExpr>(E)) {
    Place Base = lowerToPlace(ASE->getBase());
    Operand Idx = lowerToOperand(ASE->getIdx());
    if (Idx.K == Operand::Constant) {
      if (Idx.getConstVal().isInt()) {
        uint64_t CI = Idx.getConstVal().getInt().getZExtValue();
        return Base.project(
            ProjectionElem::createConstantIndex(CI, ASE->getType()),
            TheBody->getAllocator(), ASE->getExprLoc());
      }
    }
    LocalId IdxLocal = TheBody->addTemp(ASE->getIdx()->getType(),
                                        ASE->getIdx()->getExprLoc());
    Place IdxPlace(IdxLocal, ASE->getIdx()->getType(),
                   ASE->getIdx()->getExprLoc());
    emit(Statement::createAssign(IdxPlace, Rvalue::createUse(Idx),
                                 inSafeZone()));
    return Base.project(
        ProjectionElem::createIndex(IdxLocal, ASE->getType()),
        TheBody->getAllocator(), ASE->getExprLoc());
  }

  // Fallback: create a temporary for complex lvalue expressions
  Operand Op = Visit(const_cast<Expr *>(E));
  LocalId Tmp = TheBody->addTemp(E->getType(), E->getExprLoc());
  Place TmpPlace(Tmp, E->getType(), E->getExprLoc());
  emit(Statement::createAssign(TmpPlace, Rvalue::createUse(Op),
                               inSafeZone()));
  return TmpPlace;
}

Operand BSCIRBuilder::lowerToOperand(const Expr *E) {
  // Only an integer constant expression folds; a const variable is a load.
  if (E->getType()->isIntegerType() && !E->isValueDependent())
    if (std::optional<llvm::APSInt> V = E->getIntegerConstantExpr(Ctx))
      return Operand::createConstant(APValue(*V), E->getType());
  return Visit(const_cast<Expr *>(E));
}

void BSCIRBuilder::lowerDiscardedExpr(const Expr *E) {
  // A discarded comma discards both of its operands.
  if (const auto *BO = dyn_cast<BinaryOperator>(E->IgnoreParens()))
    if (BO->getOpcode() == BO_Comma) {
      lowerDiscardedExpr(BO->getLHS());
      lowerDiscardedExpr(BO->getRHS());
      return;
    }

  Operand Op = lowerToOperand(E);
  // An identity cast emits nothing, so look through it for the load it wraps.
  const Expr *Load = E->IgnoreParens();
  while (const auto *CE = dyn_cast<CastExpr>(Load)) {
    if (CE->getCastKind() != CK_NoOp)
      break;
    Load = CE->getSubExpr()->IgnoreParens();
  }
  // A discarded lvalue-to-rvalue conversion still loads the place.
  const auto *ICE = dyn_cast<ImplicitCastExpr>(Load);
  if (ICE && ICE->getCastKind() == CK_LValueToRValue &&
      (Op.K == Operand::Copy || Op.K == Operand::Move)) {
    LocalId Tmp = TheBody->addTemp(E->getType(), E->getExprLoc());
    Place TmpPlace(Tmp, E->getType(), E->getExprLoc());
    emit(Statement::createAssign(TmpPlace, Rvalue::createUse(Op),
                                 inSafeZone(), E, E->getExprLoc()));
  }
}

//===----------------------------------------------------------------------===//
// Parameter Lowering
//===----------------------------------------------------------------------===//

void BSCIRBuilder::lowerParams() {
  // Local 0 = return slot
  QualType RetTy = FD.getReturnType();
  TheBody->addLocal(RetTy, nullptr, "_0", false, FD.getLocation());

  // Locals 1..N = parameters
  for (unsigned I = 0; I < FD.getNumParams(); ++I) {
    const ParmVarDecl *PD = FD.getParamDecl(I);
    LocalId Id = TheBody->addLocal(PD->getType(), PD, PD->getName(), false,
                                   PD->getLocation());
    VarMap[PD] = Id;
  }
  TheBody->NumParams = FD.getNumParams();
}

//===----------------------------------------------------------------------===//
// Label/Goto Support
//===----------------------------------------------------------------------===//

BasicBlockId BSCIRBuilder::getOrCreateLabelBlock(LabelDecl *LD) {
  auto It = LabelMap.find(LD);
  if (It != LabelMap.end())
    return It->second;
  BasicBlockId BB = createBlock();
  LabelMap[LD] = BB;
  return BB;
}

//===----------------------------------------------------------------------===//
// Scope Cleanup
//===----------------------------------------------------------------------===//

/// Check whether a type needs an explicit Drop terminator (owned pointer or
/// struct with owned fields / move semantics).
/// NOTE: file-local for now. Promote to a header if other passes need it.
static bool needsDrop(QualType Ty) {
  if (Ty.isOwnedPointer())
    return true;
  if (Ty->isRecordType() && Ty.isOrContainsOwned(BSCLookThrough::NoPointer))
    return true;
  return false;
}

void BSCIRBuilder::emitLocalsCleanup(ArrayRef<LocalId> Locals,
                                      SourceLocation Loc, CleanupKind CK) {
  for (LocalId L : llvm::reverse(Locals)) {
    const LocalDecl &LD = TheBody->getLocal(L);
    if (needsDrop(LD.Ty)) {
      SourceLocation DropLoc = Loc.isValid() ? Loc : LD.DeclLoc;
      Place P(L, LD.Ty, DropLoc);
      BasicBlockId SuccBB = createBlock();
      setTerminator(Terminator::createDrop(P, SuccBB, inSafeZone()));
      TheBody->getBlock(CurrentBlock).Term.Loc = DropLoc;
      switchToBlock(SuccBB);
    }
    if (CK == CleanupKind::DropAndStorageDead)
      emit(Statement::createStorageDead(L, inSafeZone()));
  }
}

void BSCIRBuilder::emitScopeCleanup(unsigned TargetDepth,
                                     SourceLocation ScopeEndLoc) {
  // Emit Drop + StorageDead for all locals in scopes above TargetDepth,
  // top-down (reverse declaration order).
  // Does NOT pop scopes — used by break/continue/goto/return where other
  // code paths still need the scope stack intact.
  for (unsigned I = ScopeStack.size(); I > TargetDepth; --I)
    emitLocalsCleanup(ScopeStack[I - 1].Locals, ScopeEndLoc);
}

void BSCIRBuilder::emitScopeExit(SourceLocation ScopeEndLoc) {
  // Emit Drop + StorageDead for the topmost scope, then pop it.
  // Used at normal scope end (compound '}', for-loop exit, switch exit).
  emitLocalsCleanup(ScopeStack.back().Locals, ScopeEndLoc);
  ScopeStack.pop_back();
}

//===----------------------------------------------------------------------===//
// Recursive Statement Lowering
//===----------------------------------------------------------------------===//

void BSCIRBuilder::lowerStmt(const Stmt *S) {
  if (!S)
    return;

  if (auto *CS = dyn_cast<CompoundStmt>(S)) {
    lowerCompoundStmt(CS);
    return;
  }

  if (auto *IS = dyn_cast<IfStmt>(S)) {
    lowerIfStmt(IS);
    return;
  }

  if (auto *WS = dyn_cast<WhileStmt>(S)) {
    lowerWhileStmt(WS);
    return;
  }

  if (auto *FS = dyn_cast<ForStmt>(S)) {
    lowerForStmt(FS);
    return;
  }

  if (auto *DS = dyn_cast<DoStmt>(S)) {
    lowerDoWhileStmt(DS);
    return;
  }

  if (auto *SS = dyn_cast<SwitchStmt>(S)) {
    lowerSwitchStmt(SS);
    return;
  }

  if (auto *BS = dyn_cast<BreakStmt>(S)) {
    lowerBreakStmt(BS);
    return;
  }

  if (auto *CS = dyn_cast<ContinueStmt>(S)) {
    lowerContinueStmt(CS);
    return;
  }

  if (auto *GS = dyn_cast<GotoStmt>(S)) {
    lowerGotoStmt(GS);
    return;
  }

  if (auto *SC = dyn_cast<SwitchCase>(S)) {
    lowerSwitchCase(SC);
    return;
  }

  if (auto *LS = dyn_cast<LabelStmt>(S)) {
    lowerLabelStmt(LS);
    return;
  }

  if (auto *RS = dyn_cast<ReturnStmt>(S)) {
    lowerReturnStmt(RS);
    return;
  }

  if (auto *DS = dyn_cast<DeclStmt>(S)) {
    VisitDeclStmt(const_cast<DeclStmt *>(DS));
    return;
  }

  // NullStmt: bare semicolons — skip silently.
  if (isa<NullStmt>(S))
    return;

  if (auto *AS = dyn_cast<AttributedStmt>(S)) {
    SafeZoneSpecifier Zone = SafeZoneAttr::getSafeZoneSpec(AS);
    if (Zone != SZ_None)
      SafeZoneStack.push_back(Zone == SZ_Safe);
    lowerStmt(AS->getSubStmt());
    if (Zone != SZ_None)
      SafeZoneStack.pop_back();
    return;
  }

  // Expression statements
  if (auto *E = dyn_cast<Expr>(S)) {
    lowerDiscardedExpr(E);
    return;
  }

  // Fallback: emit nop
  emit(Statement::createNop(inSafeZone(), S->getBeginLoc()));
}

void BSCIRBuilder::lowerCompoundStmt(const CompoundStmt *CS) {
  // Push scope for StorageDead tracking
  ScopeStack.push_back({});

  for (const Stmt *S : CS->body())
    lowerStmt(S);

  emitScopeExit(CS->getRBracLoc());
}

void BSCIRBuilder::lowerIfStmt(const IfStmt *IS) {
  BasicBlockId ThenBB = createBlock();
  BasicBlockId ElseBB = createBlock();
  BasicBlockId JoinBB = createBlock();

  // The untaken branch is still lowered: a goto may enter it.
  emitCondBranch(IS->getCond(), ThenBB, ElseBB);

  // Then branch
  switchToBlock(ThenBB);
  lowerStmt(IS->getThen());
  emitFallthrough(JoinBB);

  // Else branch
  switchToBlock(ElseBB);
  if (IS->getElse())
    lowerStmt(IS->getElse());
  emitFallthrough(JoinBB);

  // Continue from join
  switchToBlock(JoinBB);
}

void BSCIRBuilder::emitBoolSwitch(Operand Cond, BasicBlockId TrueBB,
                                  BasicBlockId FalseBB) {
  SmallVector<std::pair<llvm::APInt, BasicBlockId>, 4> Targets;
  Targets.push_back({llvm::APInt(1, 0), FalseBB});
  setTerminator(Terminator::createSwitchInt(std::move(Cond),
                                            std::move(Targets), TrueBB,
                                            inSafeZone()));
}

void BSCIRBuilder::emitCondBranch(const Expr *Cond, BasicBlockId TrueBB,
                                  BasicBlockId FalseBB) {
  Operand CondOp = lowerToOperand(Cond);
  if (CondOp.K == Operand::Constant && CondOp.getConstVal().isInt()) {
    bool IsTrue = CondOp.getConstVal().getInt() != 0;
    setTerminator(Terminator::createGoto(IsTrue ? TrueBB : FalseBB,
                                         inSafeZone()));
    return;
  }
  emitBoolSwitch(std::move(CondOp), TrueBB, FalseBB);
}

void BSCIRBuilder::lowerWhileStmt(const WhileStmt *WS) {
  BasicBlockId CondBB = createBlock();
  BasicBlockId BodyBB = createBlock();
  BasicBlockId ExitBB = createBlock();

  // Goto cond
  setTerminator(Terminator::createGoto(CondBB, inSafeZone()));

  // Condition block
  switchToBlock(CondBB);
  emitCondBranch(WS->getCond(), BodyBB, ExitBB);

  // Body block
  switchToBlock(BodyBB);
  BreakableScopes.push_back(
      {ExitBB, CondBB, /*HasContinue=*/true,
       static_cast<unsigned>(ScopeStack.size())});
  lowerStmt(WS->getBody());
  BreakableScopes.pop_back();
  emitFallthrough(CondBB);

  // Exit
  switchToBlock(ExitBB);
}

void BSCIRBuilder::lowerForStmt(const ForStmt *FS) {
  bool PushedInitScope = false;
  if (isa_and_nonnull<DeclStmt>(FS->getInit())) {
    ScopeStack.push_back({});
    PushedInitScope = true;
  }

  // Lower init in current block
  if (FS->getInit())
    lowerStmt(FS->getInit());

  BasicBlockId CondBB = createBlock();
  BasicBlockId BodyBB = createBlock();
  BasicBlockId IncrBB = createBlock();
  BasicBlockId ExitBB = createBlock();

  // Goto cond
  setTerminator(Terminator::createGoto(CondBB, inSafeZone()));

  // Condition block
  switchToBlock(CondBB);
  if (!FS->getCond()) {
    // No condition = always true (for(;;))
    setTerminator(Terminator::createGoto(BodyBB, inSafeZone()));
  } else {
    emitCondBranch(FS->getCond(), BodyBB, ExitBB);
  }

  // Body block
  switchToBlock(BodyBB);
  BreakableScopes.push_back(
      {ExitBB, IncrBB, /*HasContinue=*/true,
       static_cast<unsigned>(ScopeStack.size())});
  lowerStmt(FS->getBody());
  BreakableScopes.pop_back();
  emitFallthrough(IncrBB);

  // Increment block
  switchToBlock(IncrBB);
  if (FS->getInc())
    lowerDiscardedExpr(FS->getInc());
  setTerminator(Terminator::createGoto(CondBB, inSafeZone()));

  // Exit
  switchToBlock(ExitBB);

  // Emit Drop + StorageDead for init-declaration variables at loop exit
  if (PushedInitScope)
    emitScopeExit(FS->getRParenLoc());
}

void BSCIRBuilder::lowerDoWhileStmt(const DoStmt *DS) {
  BasicBlockId BodyBB = createBlock();
  BasicBlockId CondBB = createBlock();
  BasicBlockId ExitBB = createBlock();

  // Goto body
  setTerminator(Terminator::createGoto(BodyBB, inSafeZone()));

  // Body block
  switchToBlock(BodyBB);
  BreakableScopes.push_back(
      {ExitBB, CondBB, /*HasContinue=*/true,
       static_cast<unsigned>(ScopeStack.size())});
  lowerStmt(DS->getBody());
  BreakableScopes.pop_back();
  emitFallthrough(CondBB);

  // Condition block
  switchToBlock(CondBB);
  emitCondBranch(DS->getCond(), BodyBB, ExitBB);

  // Exit
  switchToBlock(ExitBB);
}

// A switch body compound shares the switch scope, so its zones open here.
static const Stmt *peelSafeZones(const Stmt *S,
                                 SmallVectorImpl<bool> &Zones) {
  while (const auto *AS = dyn_cast_or_null<AttributedStmt>(S)) {
    SafeZoneSpecifier Zone = SafeZoneAttr::getSafeZoneSpec(AS);
    if (Zone == SZ_None)
      break;
    Zones.push_back(Zone == SZ_Safe);
    S = AS->getSubStmt();
  }
  return S;
}

void BSCIRBuilder::lowerSwitchStmt(const SwitchStmt *SS) {
  Operand Discr = lowerToOperand(SS->getCond());
  BasicBlockId DiscrBB = CurrentBlock;
  BasicBlockId ExitBB = createBlock();

  // Declarations in case regions are scoped to the switch body.
  ScopeStack.push_back({});
  SwitchScopes.push_back({});
  BreakableScopes.push_back(
      {ExitBB, {0}, /*HasContinue=*/false,
       static_cast<unsigned>(ScopeStack.size())});

  // Statements before the first case label are reachable only by goto.
  switchToBlock(createBlock());
  SmallVector<bool, 2> Zones;
  const Stmt *Body = peelSafeZones(SS->getBody(), Zones);
  SafeZoneStack.append(Zones.begin(), Zones.end());
  if (const auto *CS = dyn_cast_or_null<CompoundStmt>(Body)) {
    // The body compound shares the switch scope pushed above.
    for (const Stmt *S : CS->body())
      lowerStmt(S);
  } else {
    lowerStmt(Body);
  }
  SafeZoneStack.truncate(SafeZoneStack.size() - Zones.size());
  emitFallthrough(ExitBB);

  BreakableScopes.pop_back();
  SwitchScope Sw = SwitchScopes.pop_back_val();
  BasicBlockId DefaultBB = Sw.DefaultBB.value_or(ExitBB);

  switchToBlock(DiscrBB);
  if (Discr.K == Operand::Constant && Discr.getConstVal().isInt()) {
    BasicBlockId Target = DefaultBB;
    for (const auto &T : Sw.Targets) {
      if (llvm::APInt::isSameValue(T.first, Discr.getConstVal().getInt())) {
        Target = T.second;
        break;
      }
    }
    setTerminator(Terminator::createGoto(Target, inSafeZone()));
  } else {
    setTerminator(Terminator::createSwitchInt(std::move(Discr),
                                              std::move(Sw.Targets), DefaultBB,
                                              inSafeZone()));
  }

  switchToBlock(ExitBB);
  emitScopeExit(SS->getEndLoc());
}

void BSCIRBuilder::lowerSwitchCase(const SwitchCase *SC) {
  BasicBlockId BB = createBlock();
  if (!SwitchScopes.empty()) {
    SwitchScope &Sw = SwitchScopes.back();
    if (const auto *CS = dyn_cast<CaseStmt>(SC)) {
      Expr::EvalResult Result;
      if (CS->getLHS()->EvaluateAsInt(Result, Ctx))
        Sw.Targets.push_back({Result.Val.getInt(), BB});
    } else {
      Sw.DefaultBB = BB;
    }
  }
  emitFallthrough(BB);
  switchToBlock(BB);
  lowerStmt(SC->getSubStmt());
}

void BSCIRBuilder::lowerBreakStmt(const BreakStmt *BS) {
  if (BreakableScopes.empty())
    return;
  emitScopeCleanup(BreakableScopes.back().ScopeDepth, BS->getBreakLoc());
  setTerminator(Terminator::createGoto(BreakableScopes.back().BreakTarget,
                                       inSafeZone()));
  // Create fresh unreachable block for dead code after break
  BasicBlockId DeadBB = createBlock();
  switchToBlock(DeadBB);
}

void BSCIRBuilder::lowerContinueStmt(const ContinueStmt *CS) {
  // Walk up the breakable scope stack to find the nearest loop (HasContinue).
  // Switch statements push scopes with HasContinue=false, so we must skip them.
  for (int I = BreakableScopes.size() - 1; I >= 0; --I) {
    const auto &Scope = BreakableScopes[I];
    if (Scope.HasContinue) {
      emitScopeCleanup(Scope.ScopeDepth, CS->getContinueLoc());
      setTerminator(Terminator::createGoto(Scope.ContinueTarget,
                                           inSafeZone()));
      break;
    }
  }
  // Create fresh unreachable block for dead code after continue
  BasicBlockId DeadBB = createBlock();
  switchToBlock(DeadBB);
}

void BSCIRBuilder::lowerGotoStmt(const GotoStmt *GS) {
  BasicBlockId TargetBB = getOrCreateLabelBlock(GS->getLabel());
  // Emit StorageDead for locals between current scope and the label's scope.
  // prescanLabels() has already recorded every label's depth, so the lookup
  // always succeeds for valid programs.
  auto It = LabelScopeDepth.find(GS->getLabel());
  unsigned TargetDepth = (It != LabelScopeDepth.end())
                             ? It->second
                             : ScopeStack.size(); // no cleanup if unknown
  emitScopeCleanup(TargetDepth, GS->getGotoLoc());
  setTerminator(Terminator::createGoto(TargetBB, inSafeZone()));
  // Create fresh block for dead code after goto
  BasicBlockId DeadBB = createBlock();
  switchToBlock(DeadBB);
}

void BSCIRBuilder::enterLabelBlock(const LabelStmt *LS) {
  BasicBlockId LabelBB = getOrCreateLabelBlock(LS->getDecl());
  // Record scope depth at the label for goto cleanup
  LabelScopeDepth[LS->getDecl()] = ScopeStack.size();
  emitFallthrough(LabelBB);
  switchToBlock(LabelBB);
}

void BSCIRBuilder::lowerLabelStmt(const LabelStmt *LS) {
  enterLabelBlock(LS);
  // Lower the sub-statement
  lowerStmt(LS->getSubStmt());
}

void BSCIRBuilder::lowerReturnStmt(const ReturnStmt *RS) {
  // Lower return value and assign to _0
  VisitReturnStmt(const_cast<ReturnStmt *>(RS));
  // Emit Drop + StorageDead for all locals in all scopes.
  // Use the return statement's location for drop diagnostics.
  emitScopeCleanup(0, RS->getReturnLoc());
  // Emit Drop for owned parameters (not tracked in ScopeStack).
  // Drops are emitted unconditionally; if the parameter was already moved
  // (e.g., returned via `_0 = move(_1)`), the ownership analysis sees the
  // Moved state at the drop point and treats it as a no-op.
  SmallVector<LocalId, 4> ParamLocals;
  for (unsigned I = TheBody->NumParams; I >= 1; --I)
    ParamLocals.push_back(LocalId{I});
  emitLocalsCleanup(ParamLocals, RS->getReturnLoc(), CleanupKind::DropOnly);
  // Goto return block
  setTerminator(Terminator::createGoto(ReturnBlock, inSafeZone()));
  // Create fresh block for dead code after return
  BasicBlockId DeadBB = createBlock();
  switchToBlock(DeadBB);
}

//===----------------------------------------------------------------------===//
// StmtVisitor Methods
//===----------------------------------------------------------------------===//

Operand BSCIRBuilder::VisitDeclRefExpr(DeclRefExpr *E) {
  if (auto *VD = dyn_cast<VarDecl>(E->getDecl())) {
    LocalId Id = getOrCreateLocal(VD);
    Place P(Id, VD->getType(), E->getLocation());
    if (shouldMove(E))
      return Operand::createMove(P);
    return Operand::createCopy(P);
  }
  return Operand::createConstant(APValue(), E->getType());
}

Operand BSCIRBuilder::VisitIntegerLiteral(IntegerLiteral *E) {
  return Operand::createConstant(APValue(llvm::APSInt(E->getValue(),
                                                E->getType()->isUnsignedIntegerType())),
                                 E->getType());
}

Operand BSCIRBuilder::VisitFloatingLiteral(FloatingLiteral *E) {
  return Operand::createConstant(APValue(E->getValue()), E->getType());
}

Operand BSCIRBuilder::VisitCharacterLiteral(CharacterLiteral *E) {
  return Operand::createConstant(
      APValue(llvm::APSInt(llvm::APInt(32, E->getValue()), true)), E->getType());
}

Operand BSCIRBuilder::VisitStringLiteral(StringLiteral *E) {
  // getString() asserts on wide strings (L"...", u"...", U"...").
  if (E->getCharByteWidth() == 1)
    return Operand::createStringConstant(E->getString(), E->getType());
  // Wide string: treat as opaque constant.
  return Operand::createConstant(APValue(), E->getType());
}

Operand BSCIRBuilder::VisitBinaryOperator(BinaryOperator *BO) {
  if (BO->isAssignmentOp()) {
    Place Dest = lowerToPlace(BO->getLHS());
    Operand Src = lowerToOperand(BO->getRHS());

    if (BO->isCompoundAssignmentOp()) {
      Operand DestOp = Operand::createCopy(Dest);
      BinaryOperatorKind CompOp =
          BinaryOperator::getOpForCompoundAssignment(BO->getOpcode());
      LocalId Tmp = TheBody->addTemp(BO->getType(), BO->getExprLoc());
      Place TmpPlace(Tmp, BO->getType(), BO->getExprLoc());
      emit(Statement::createAssign(
          TmpPlace, Rvalue::createBinaryOp(CompOp, DestOp, Src),
          inSafeZone(), BO, BO->getExprLoc()));
      emit(Statement::createAssign(Dest, Rvalue::createUse(
                                              Operand::createCopy(TmpPlace)),
                                   inSafeZone(), BO, BO->getExprLoc()));
      return Operand::createCopy(Dest);
    }

    emit(Statement::createAssign(Dest, Rvalue::createUse(Src),
                                 inSafeZone(), BO, BO->getExprLoc()));
    return Operand::createCopy(Dest);
  }

  // Short-circuit logical operators: && and ||
  if (BO->getOpcode() == BO_LAnd || BO->getOpcode() == BO_LOr) {
    bool IsAnd = (BO->getOpcode() == BO_LAnd);

    BasicBlockId ShortBB = createBlock();  // short-circuit block
    BasicBlockId RhsBB = createBlock();    // evaluate RHS block
    BasicBlockId JoinBB = createBlock();   // join block

    // For &&: if LHS truthy → eval RHS, otherwise short-circuit to 0
    // For ||: if LHS truthy → short-circuit to 1, otherwise eval RHS
    emitCondBranch(BO->getLHS(), IsAnd ? RhsBB : ShortBB,
                   IsAnd ? ShortBB : RhsBB);

    // Result temporary
    LocalId Result = TheBody->addTemp(BO->getType(), BO->getExprLoc());
    Place ResultPlace(Result, BO->getType(), BO->getExprLoc());

    // Short-circuit block: result = 0 (&&) or 1 (||)
    switchToBlock(ShortBB);
    int ShortVal = IsAnd ? 0 : 1;
    Operand ShortOp = Operand::createConstant(
        APValue(llvm::APSInt(llvm::APInt(32, ShortVal), false)), BO->getType());
    emit(Statement::createAssign(ResultPlace, Rvalue::createUse(ShortOp),
                                 inSafeZone(), BO, BO->getExprLoc()));
    setTerminator(Terminator::createGoto(JoinBB, inSafeZone()));

    // RHS block: eval RHS, assign to result
    switchToBlock(RhsBB);
    Operand RHS = lowerToOperand(BO->getRHS());
    emit(Statement::createAssign(ResultPlace, Rvalue::createUse(RHS),
                                 inSafeZone(), BO, BO->getExprLoc()));
    setTerminator(Terminator::createGoto(JoinBB, inSafeZone()));

    // Continue in join block
    switchToBlock(JoinBB);
    return Operand::createCopy(ResultPlace);
  }

  // Comma operator: evaluate LHS for side effects, return RHS.
  if (BO->getOpcode() == BO_Comma) {
    lowerDiscardedExpr(BO->getLHS());
    return lowerToOperand(BO->getRHS());
  }

  const Expr *LhsE = BO->getLHS();
  const Expr *RhsE = BO->getRHS();
  // LLVM 21 wraps a null pointer constant in <NullToPointer> when it is
  // compared against a pointer (LLVM 15 attached the literal directly).
  // Lower the literal itself so the null constant stays inline in the
  // comparison (BinOp(==, copy(p), const 0)) instead of materializing a
  // Cast temp.
  if (BO->isComparisonOp() || BO->isEqualityOp()) {
    for (const Expr **E : {&LhsE, &RhsE})
      if (const auto *ICE = dyn_cast<ImplicitCastExpr>(*E))
        if (ICE->getCastKind() == CK_NullToPointer &&
            isa<CXXNullPtrLiteralExpr>(ICE->getSubExpr()))
          *E = ICE->getSubExpr();
  }
  Operand LHS = lowerToOperand(LhsE);
  Operand RHS = lowerToOperand(RhsE);

  // For comparison operators, force copy — comparing reads values without
  // consuming ownership. Convert any Move to Copy.
  if (BO->isComparisonOp() || BO->isEqualityOp()) {
    if (LHS.K == Operand::Move)
      LHS = Operand::createCopy(LHS.getPlace());
    if (RHS.K == Operand::Move)
      RHS = Operand::createCopy(RHS.getPlace());
  }

  LocalId Tmp = TheBody->addTemp(BO->getType(), BO->getExprLoc());
  Place TmpPlace(Tmp, BO->getType(), BO->getExprLoc());
  emit(Statement::createAssign(
      TmpPlace, Rvalue::createBinaryOp(BO->getOpcode(), LHS, RHS),
      inSafeZone(), BO, BO->getExprLoc()));
  return Operand::createCopy(TmpPlace);
}

Operand BSCIRBuilder::VisitUnaryOperator(UnaryOperator *UO) {
  UnaryOperatorKind Op = UO->getOpcode();

  // BSC borrow operators
  if (Op == UO_AddrMut || Op == UO_AddrMutDeref) {
    Place P = lowerToPlace(UO->getSubExpr());
    unsigned RId = NextRegionId++;
    if (Op == UO_AddrMutDeref) {
      LocalId Tmp = TheBody->addTemp(UO->getType(), UO->getExprLoc());
      Place TmpPlace(Tmp, UO->getType(), UO->getExprLoc());
      // `&_Mut *p` addresses the pointee, exactly like `&*p`.
      AddrOfOrigins[Tmp] = P.project(
          ProjectionElem::createDeref(
              UO->getSubExpr()->getType()->getPointeeType()),
          TheBody->getAllocator(), UO->getOperatorLoc());
      emit(Statement::createAssign(
          TmpPlace,
          Rvalue::createRef(BorrowKind::Mut, P, /*IsReborrow=*/true, RId),
          inSafeZone(), UO, UO->getExprLoc()));
      return Operand::createCopy(TmpPlace);
    }
    LocalId Tmp = TheBody->addTemp(UO->getType(), UO->getExprLoc());
    Place TmpPlace(Tmp, UO->getType(), UO->getExprLoc());
    AddrOfOrigins[Tmp] = P;
    emit(Statement::createAssign(
        TmpPlace, Rvalue::createRef(BorrowKind::Mut, P, /*IsReborrow=*/false, RId),
        inSafeZone(), UO, UO->getExprLoc()));
    return Operand::createCopy(TmpPlace);
  }

  if (Op == UO_AddrConst || Op == UO_AddrConstDeref) {
    Place P = lowerToPlace(UO->getSubExpr());
    bool IsReborrow = (Op == UO_AddrConstDeref);
    unsigned RId = NextRegionId++;
    LocalId Tmp = TheBody->addTemp(UO->getType(), UO->getExprLoc());
    Place TmpPlace(Tmp, UO->getType(), UO->getExprLoc());
    AddrOfOrigins[Tmp] =
        IsReborrow ? P.project(ProjectionElem::createDeref(
                                   UO->getSubExpr()->getType()->getPointeeType()),
                               TheBody->getAllocator(), UO->getOperatorLoc())
                   : P;
    emit(Statement::createAssign(
        TmpPlace, Rvalue::createRef(BorrowKind::Shared, P, IsReborrow, RId),
        inSafeZone(), UO, UO->getExprLoc()));
    return Operand::createCopy(TmpPlace);
  }

  if (Op == UO_AddrTake) {
    Place P = lowerToPlace(UO->getSubExpr());
    LocalId Tmp = TheBody->addTemp(UO->getType(), UO->getExprLoc());
    Place TmpPlace(Tmp, UO->getType(), UO->getExprLoc());
    AddrOfOrigins[Tmp] = P;
    emit(Statement::createAssign(
        TmpPlace, Rvalue::createAddrTake(P),
        inSafeZone(), UO, UO->getExprLoc()));
    return Operand::createCopy(TmpPlace);
  }

  // C-style address-of
  // C-style &: no RegionId — raw pointers don't participate in borrow checking.
  if (Op == UO_AddrOf) {
    Place P = lowerToPlace(UO->getSubExpr());
    LocalId Tmp = TheBody->addTemp(UO->getType(), UO->getExprLoc());
    Place TmpPlace(Tmp, UO->getType(), UO->getExprLoc());
    AddrOfOrigins[Tmp] = P;
    emit(Statement::createAssign(
        TmpPlace, Rvalue::createAddressOf(P),
        inSafeZone(), UO, UO->getExprLoc()));
    return Operand::createCopy(TmpPlace);
  }

  // Dereference: reads through the pointer but does NOT consume it.
  // Force a copy even if the pointer is _Owned.
  if (Op == UO_Deref) {
    Place SubPlace = lowerToPlace(UO->getSubExpr());
    Operand Sub = Operand::createCopy(SubPlace);
    LocalId Tmp = TheBody->addTemp(UO->getSubExpr()->getType(),
                                   UO->getExprLoc());
    Place TmpPlace(Tmp, UO->getSubExpr()->getType(), UO->getExprLoc());
    emit(Statement::createAssign(TmpPlace, Rvalue::createUse(Sub),
                                 inSafeZone(), UO, UO->getExprLoc()));
    Place Derefed = TmpPlace.project(
        ProjectionElem::createDeref(UO->getType()),
        TheBody->getAllocator());
    return Operand::createCopy(Derefed);
  }

  // Pre/Post increment/decrement: decompose into BinOp + write-back
  if (Op == UO_PreInc || Op == UO_PreDec ||
      Op == UO_PostInc || Op == UO_PostDec) {
    bool IsInc = (Op == UO_PreInc || Op == UO_PostInc);
    bool IsPre = (Op == UO_PreInc || Op == UO_PreDec);

    Place Dest = lowerToPlace(UO->getSubExpr());

    // Build the "1" constant with the correct bit-width for the operand type.
    // For pointer types, use the target pointer width; for integers, use the
    // type's actual width so downstream analyses see consistent bit-widths.
    QualType OpTy = UO->getSubExpr()->getType();
    unsigned BitWidth = OpTy->isPointerType()
        ? Ctx.getTargetInfo().getPointerWidth(LangAS::Default)
        : Ctx.getTypeSize(OpTy);
    bool IsUnsigned = OpTy->isUnsignedIntegerType() || OpTy->isPointerType();
    Operand One = Operand::createConstant(
        APValue(llvm::APSInt(llvm::APInt(BitWidth, 1), IsUnsigned)),
        UO->getType());

    if (!IsPre) {
      // Post: save old value first
      LocalId Old = TheBody->addTemp(UO->getType(), UO->getExprLoc());
      Place OldPlace(Old, UO->getType(), UO->getExprLoc());
      emit(Statement::createAssign(OldPlace,
                                   Rvalue::createUse(Operand::createCopy(Dest)),
                                   inSafeZone(), UO, UO->getExprLoc()));

      // new = old +/- 1
      LocalId New = TheBody->addTemp(UO->getType(), UO->getExprLoc());
      Place NewPlace(New, UO->getType(), UO->getExprLoc());
      emit(Statement::createAssign(
          NewPlace,
          Rvalue::createBinaryOp(IsInc ? BO_Add : BO_Sub,
                                 Operand::createCopy(Dest), One),
          inSafeZone(), UO, UO->getExprLoc()));

      // write back: dest = new
      emit(Statement::createAssign(Dest,
                                   Rvalue::createUse(Operand::createCopy(NewPlace)),
                                   inSafeZone(), UO, UO->getExprLoc()));

      // Post returns the old value
      return Operand::createCopy(OldPlace);
    }

    // Pre: new = old +/- 1, write back, return new
    LocalId New = TheBody->addTemp(UO->getType(), UO->getExprLoc());
    Place NewPlace(New, UO->getType(), UO->getExprLoc());
    emit(Statement::createAssign(
        NewPlace,
        Rvalue::createBinaryOp(IsInc ? BO_Add : BO_Sub,
                               Operand::createCopy(Dest), One),
        inSafeZone(), UO, UO->getExprLoc()));

    // write back: dest = new
    emit(Statement::createAssign(Dest,
                                 Rvalue::createUse(Operand::createCopy(NewPlace)),
                                 inSafeZone(), UO, UO->getExprLoc()));

    return Operand::createCopy(NewPlace);
  }

  // Other unary ops
  Operand Sub = lowerToOperand(UO->getSubExpr());
  LocalId Tmp = TheBody->addTemp(UO->getType(), UO->getExprLoc());
  Place TmpPlace(Tmp, UO->getType(), UO->getExprLoc());
  emit(Statement::createAssign(
      TmpPlace, Rvalue::createUnaryOp(Op, Sub),
      inSafeZone(), UO, UO->getExprLoc()));
  return Operand::createCopy(TmpPlace);
}

Operand BSCIRBuilder::VisitCallExpr(CallExpr *CE) {
  const FunctionDecl *CalleeDecl = CE->getDirectCallee();

  // For direct calls, the callee is a constant placeholder (the Decl carries
  // the identity). For indirect calls (function pointers), lower the callee
  // expression so that the function pointer local is preserved in the IR.
  Operand Callee = CalleeDecl
      ? Operand::createConstant(APValue(), CE->getCallee()->getType())
      : lowerToOperand(CE->getCallee());

  // Extract FunctionProtoType from callee for indirect call ensure_init support.
  const FunctionProtoType *CalleeProtoType = nullptr;
  {
    QualType CalleeType = CE->getCallee()->getType();
    if (const auto *FnPtr = CalleeType->getAs<PointerType>())
      CalleeProtoType = FnPtr->getPointeeType()->getAs<FunctionProtoType>();
    else
      CalleeProtoType = CalleeType->getAs<FunctionProtoType>();
  }

  SmallVector<Operand, 4> Args;
  SmallVector<std::optional<Place>, 4> ArgPlaces;
  for (unsigned I = 0; I < CE->getNumArgs(); ++I) {
    Operand Arg = lowerToOperand(CE->getArg(I));
    if (shouldMove(CE->getArg(I)) && Arg.K == Operand::Copy) {
      Arg.K = Operand::Move;
    }
    // Capture address-of origin for ensure_init support
    ArgPlaces.push_back(addrOfOrigin(Arg));
    Args.push_back(std::move(Arg));
  }

  LocalId Dest = TheBody->addTemp(CE->getType(), CE->getExprLoc());
  Place DestPlace(Dest, CE->getType(), CE->getExprLoc());

  // The prototype was already peeled off a function pointer, so an indirect
  // noreturn call diverges like a direct one.
  bool Diverges = (CalleeDecl && CalleeDecl->isNoReturn()) ||
                  (CalleeProtoType && CalleeProtoType->getNoReturnAttr());

  BasicBlockId Successor = createBlock();

  setTerminator(Terminator::createCall(
      std::move(Callee), std::move(Args), DestPlace, Successor,
      CalleeDecl, inSafeZone(), CE, CE->getExprLoc(), Diverges,
      std::move(ArgPlaces), CalleeProtoType));

  switchToBlock(Successor);

  return Operand::createCopy(DestPlace);
}

Operand BSCIRBuilder::VisitCastExpr(CastExpr *CE) {
  if (CE->getCastKind() == CK_NoOp ||
      CE->getCastKind() == CK_LValueToRValue) {
    return lowerToOperand(CE->getSubExpr());
  }

  // If casting to a non-pointer type (e.g., _Owned ptr to _Bool), force copy.
  // The cast doesn't transfer ownership — it just reads the pointer value.
  Operand Sub = [&]() -> Operand {
    QualType DestTy = CE->getType();
    QualType SrcTy = CE->getSubExpr()->getType();
    if (SrcTy.isOwnedPointer() &&
        !DestTy->isPointerType()) {
      Place P = lowerToPlace(CE->getSubExpr());
      return Operand::createCopy(P);
    }
    return lowerToOperand(CE->getSubExpr());
  }();
  LocalId Tmp = TheBody->addTemp(CE->getType(), CE->getExprLoc());
  Place TmpPlace(Tmp, CE->getType(), CE->getExprLoc());
  // A pointer cast (e.g. int* -> void*) hands the address on.
  if (auto Origin = addrOfOrigin(Sub))
    AddrOfOrigins[Tmp] = *Origin;
  emit(Statement::createAssign(
      TmpPlace, Rvalue::createCast(CE->getCastKind(), Sub, CE->getType()),
      inSafeZone(), CE, CE->getExprLoc()));
  return Operand::createCopy(TmpPlace);
}

Operand BSCIRBuilder::VisitImplicitCastExpr(ImplicitCastExpr *CE) {
  return VisitCastExpr(CE);
}

// A VLA behind a pointer is sized when its declaration is reached too.
static const VariableArrayType *findVLA(const Type *T) {
  while (T) {
    // A typedef's sizes were read where the typedef was declared.
    if (isa<TypedefType>(T))
      return nullptr;
    if (const auto *AT = dyn_cast<ArrayType>(T)) {
      if (const auto *VAT = dyn_cast<VariableArrayType>(AT))
        if (VAT->getSizeExpr())
          return VAT;
      T = AT->getElementType().getTypePtr();
    } else if (const auto *PT = dyn_cast<PointerType>(T)) {
      T = PT->getPointeeType().getTypePtr();
    } else {
      // typeof, parens and other sugar wrap the type that carries the size.
      const Type *Inner =
          T->getLocallyUnqualifiedSingleStepDesugaredType().getTypePtr();
      if (Inner == T)
        return nullptr;
      T = Inner;
    }
  }
  return nullptr;
}

void BSCIRBuilder::lowerVLASizeExprs(QualType T, const Stmt *S) {
  for (const VariableArrayType *VA = findVLA(T.getTypePtr()); VA;
       VA = findVLA(VA->getElementType().getTypePtr())) {
    const Expr *Size = VA->getSizeExpr();
    Operand SizeOp = lowerToOperand(Size);
    LocalId Tmp = TheBody->addTemp(Size->getType(), Size->getExprLoc());
    Place TmpPlace(Tmp, Size->getType(), Size->getExprLoc());
    emit(Statement::createAssign(TmpPlace, Rvalue::createUse(SizeOp),
                                 inSafeZone(), S, Size->getExprLoc()));
  }
}

Operand BSCIRBuilder::VisitDeclStmt(DeclStmt *DS) {
  for (auto *D : DS->decls()) {
    if (auto *VD = dyn_cast<VarDecl>(D)) {
      // VLA size expressions are evaluated when the declaration is reached
      lowerVLASizeExprs(VD->getType(), DS);
      LocalId Id = getOrCreateLocal(VD);
      emit(Statement::createStorageLive(Id, inSafeZone(),
                                        VD->getLocation()));

      // Track this local in the current scope for StorageDead
      if (!ScopeStack.empty())
        ScopeStack.back().Locals.push_back(Id);

      if (VD->hasInit()) {
        const Expr *Init = VD->getInit();
        Operand InitOp = lowerToOperand(Init);
        Place Dest(Id, VD->getType(), VD->getLocation());
        emit(Statement::createAssign(Dest, Rvalue::createUse(InitOp),
                                     inSafeZone(), DS,
                                     VD->getLocation()));
      }
    } else if (auto *TND = dyn_cast<TypedefNameDecl>(D)) {
      // typedef int b[n]; — the size expression is evaluated here
      lowerVLASizeExprs(TND->getUnderlyingType(), DS);
    }
  }
  return Operand::createConstant(APValue(), Ctx.VoidTy);
}

Operand BSCIRBuilder::VisitReturnStmt(ReturnStmt *RS) {
  if (RS->getRetValue()) {
    Operand RetVal = lowerToOperand(RS->getRetValue());
    Place RetPlace(LocalId{0}, FD.getReturnType(), RS->getReturnLoc());
    emit(Statement::createAssign(RetPlace, Rvalue::createUse(RetVal),
                                 inSafeZone(), RS,
                                 RS->getReturnLoc()));
  }
  return Operand::createConstant(APValue(), Ctx.VoidTy);
}

Operand BSCIRBuilder::VisitMemberExpr(MemberExpr *ME) {
  if (isa<FieldDecl>(ME->getMemberDecl())) {
    Place P = lowerToPlace(ME);
    if (shouldMove(ME))
      return Operand::createMove(P);
    return Operand::createCopy(P);
  }
  return Operand::createConstant(APValue(), ME->getType());
}

Operand BSCIRBuilder::VisitArraySubscriptExpr(ArraySubscriptExpr *ASE) {
  Place P = lowerToPlace(ASE);
  return Operand::createCopy(P);
}

Operand BSCIRBuilder::VisitVAArgExpr(VAArgExpr *E) {
  // va_arg(args, type): lower the va_list sub-expression, produce a typed temp.
  lowerToOperand(E->getSubExpr());
  LocalId Tmp = TheBody->addTemp(E->getType(), E->getExprLoc());
  Place TmpPlace(Tmp, E->getType(), E->getExprLoc());
  emit(Statement::createAssign(
      TmpPlace, Rvalue::createUse(Operand::createConstant(APValue(), E->getType())),
      inSafeZone(), E, E->getExprLoc()));
  return Operand::createCopy(TmpPlace);
}

Operand BSCIRBuilder::VisitOffsetOfExpr(OffsetOfExpr *E) {
  // A non-constant offsetof evaluates its array index expressions; the offset
  // they compute is not modelled.
  for (unsigned I = 0, N = E->getNumExpressions(); I != N; ++I)
    lowerDiscardedExpr(E->getIndexExpr(I));
  LocalId Tmp = TheBody->addTemp(E->getType(), E->getExprLoc());
  Place TmpPlace(Tmp, E->getType(), E->getExprLoc());
  emit(Statement::createAssign(
      TmpPlace,
      Rvalue::createUse(Operand::createConstant(APValue(), E->getType())),
      inSafeZone(), E, E->getExprLoc()));
  return Operand::createCopy(TmpPlace);
}

Operand BSCIRBuilder::VisitPredefinedExpr(PredefinedExpr *E) {
  // __func__, __FUNCTION__, __PRETTY_FUNCTION__ — treat as string constant.
  if (auto *SL = E->getFunctionName())
    return VisitStringLiteral(const_cast<StringLiteral *>(SL));
  return Operand::createConstant(APValue(), E->getType());
}

Operand BSCIRBuilder::VisitCompoundLiteralExpr(CompoundLiteralExpr *E) {
  // (struct S){1, 2} — lower through the inner initializer.
  return lowerToOperand(E->getInitializer());
}

Operand BSCIRBuilder::VisitAtomicExpr(AtomicExpr *E) {
  // __atomic_load_n etc. — model as a Call terminator.
  SmallVector<Operand, 4> Args;
  for (unsigned I = 0; I < E->getNumSubExprs(); ++I) {
    Operand Arg = lowerToOperand(E->getSubExprs()[I]);
    Args.push_back(std::move(Arg));
  }

  LocalId Dest = TheBody->addTemp(E->getType(), E->getExprLoc());
  Place DestPlace(Dest, E->getType(), E->getExprLoc());
  BasicBlockId Successor = createBlock();

  // Build callee name from the AtomicOp enum.
  static const char *AtomicOpNames[] = {
#define BUILTIN(ID, TYPE, ATTRS)
#define ATOMIC_BUILTIN(ID, TYPE, ATTRS) #ID,
#include "clang/Basic/Builtins.inc"
  };
  std::string CalleeName = AtomicOpNames[E->getOp()];

  Operand Callee = Operand::createConstant(APValue(), E->getType());
  auto T = Terminator::createCall(
      std::move(Callee), std::move(Args), DestPlace, Successor,
      /*FD=*/nullptr, inSafeZone(), E, E->getExprLoc());
  T.getCall().CalleeName = std::move(CalleeName);
  setTerminator(std::move(T));

  switchToBlock(Successor);
  return Operand::createCopy(DestPlace);
}

Operand BSCIRBuilder::VisitImplicitValueInitExpr(ImplicitValueInitExpr *E) {
  // Zero-initialized field in an aggregate — just emit a constant, no nop.
  return Operand::createConstant(APValue(), E->getType());
}

Operand BSCIRBuilder::VisitInitListExpr(InitListExpr *ILE) {
  SmallVector<Operand, 4> Fields;
  for (unsigned I = 0; I < ILE->getNumInits(); ++I) {
    Operand FieldOp = lowerToOperand(ILE->getInit(I));
    if (shouldMove(ILE->getInit(I)) && FieldOp.K == Operand::Copy)
      FieldOp.K = Operand::Move;
    Fields.push_back(std::move(FieldOp));
  }
  LocalId Tmp = TheBody->addTemp(ILE->getType(), ILE->getExprLoc());
  Place TmpPlace(Tmp, ILE->getType(), ILE->getExprLoc());
  Rvalue RV;
  if (auto *RD = ILE->getType()->getAsRecordDecl()) {
    RV = Rvalue::createAggregate(RD, std::move(Fields));
  } else {
    QualType ElemTy;
    if (const auto *AT = ILE->getType()->getAsArrayTypeUnsafe())
      ElemTy = AT->getElementType();
    else
      ElemTy = ILE->getType();
    RV = Rvalue::createArray(ElemTy, std::move(Fields));
  }
  emit(Statement::createAssign(TmpPlace, std::move(RV), inSafeZone(), ILE,
                               ILE->getExprLoc()));
  return Operand::createCopy(TmpPlace);
}

Operand BSCIRBuilder::VisitUnaryExprOrTypeTraitExpr(
    UnaryExprOrTypeTraitExpr *E) {
  if (E->getKind() == UETT_SizeOf) {
    QualType ArgTy;
    if (E->isArgumentType()) {
      ArgTy = E->getArgumentType();
      // sizeof of a VLA type evaluates its size expressions.
      lowerVLASizeExprs(ArgTy, E);
    } else {
      ArgTy = E->getArgumentExpr()->getType();
    }
    LocalId Tmp = TheBody->addTemp(E->getType(), E->getExprLoc());
    Place TmpPlace(Tmp, E->getType(), E->getExprLoc());
    emit(Statement::createAssign(
        TmpPlace, Rvalue::createSizeOf(ArgTy),
        inSafeZone(), E, E->getExprLoc()));
    return Operand::createCopy(TmpPlace);
  }
  return Operand::createConstant(APValue(), E->getType());
}

Operand BSCIRBuilder::VisitParenExpr(ParenExpr *PE) {
  SafeZoneSpecifier Zone = PE->getSafeZoneSpec();
  bool ChangesZone = Zone != SZ_None && (Zone == SZ_Safe) != inSafeZone();
  if (Zone != SZ_None)
    SafeZoneStack.push_back(Zone == SZ_Safe);
  Operand Result = lowerToOperand(PE->getSubExpr());
  // A bare load has no statement of its own; give it one inside the zone, or
  // the enclosing statement's zone would claim the read.
  if (ChangesZone && Result.K == Operand::Copy &&
      !TheBody->getLocal(Result.getPlace().Base).IsTemp) {
    LocalId Tmp = TheBody->addTemp(PE->getType(), PE->getExprLoc());
    Place TmpPlace(Tmp, PE->getType(), PE->getExprLoc());
    emit(Statement::createAssign(TmpPlace, Rvalue::createUse(Result),
                                 inSafeZone(), PE, PE->getExprLoc()));
    Result = Operand::createCopy(TmpPlace);
  }
  if (Zone != SZ_None)
    SafeZoneStack.pop_back();
  return Result;
}

Operand BSCIRBuilder::VisitCompoundAssignOperator(CompoundAssignOperator *CAO) {
  return VisitBinaryOperator(CAO);
}

Operand BSCIRBuilder::VisitOpaqueValueExpr(OpaqueValueExpr *OVE) {
  auto It = OpaqueValueMap.find(OVE);
  if (It == OpaqueValueMap.end())
    return VisitStmt(OVE);
  return Operand::createCopy(
      Place(It->second, OVE->getType(), OVE->getExprLoc()));
}

Operand BSCIRBuilder::VisitAbstractConditionalOperator(
    AbstractConditionalOperator *CO) {
  // `a ?: b` evaluates `a` once; the opaque value resolves to that temp.
  if (auto *BCO = dyn_cast<BinaryConditionalOperator>(CO)) {
    Expr *Common = BCO->getCommon();
    Operand CommonVal = lowerToOperand(Common);
    LocalId CommonTmp =
        TheBody->addTemp(Common->getType(), Common->getExprLoc());
    Place CommonPlace(CommonTmp, Common->getType(), Common->getExprLoc());
    emit(Statement::createAssign(CommonPlace, Rvalue::createUse(CommonVal),
                                 inSafeZone(), Common,
                                 Common->getExprLoc()));
    OpaqueValueMap[BCO->getOpaqueValue()] = CommonTmp;
  }

  BasicBlockId ThenBB = createBlock();
  BasicBlockId ElseBB = createBlock();
  BasicBlockId JoinBB = createBlock();

  emitCondBranch(CO->getCond(), ThenBB, ElseBB);

  // Result temporary — shared across both branches
  LocalId Result = TheBody->addTemp(CO->getType(), CO->getExprLoc());
  Place ResultPlace(Result, CO->getType(), CO->getExprLoc());

  // Then branch: eval true expr, assign to result
  switchToBlock(ThenBB);
  Operand TrueOp = lowerToOperand(CO->getTrueExpr());
  emit(Statement::createAssign(ResultPlace, Rvalue::createUse(TrueOp),
                               inSafeZone(), CO, CO->getExprLoc()));
  setTerminator(Terminator::createGoto(JoinBB, inSafeZone()));

  // Else branch: eval false expr, assign to result
  switchToBlock(ElseBB);
  Operand FalseOp = lowerToOperand(CO->getFalseExpr());
  emit(Statement::createAssign(ResultPlace, Rvalue::createUse(FalseOp),
                               inSafeZone(), CO, CO->getExprLoc()));
  setTerminator(Terminator::createGoto(JoinBB, inSafeZone()));

  // Continue in join block
  switchToBlock(JoinBB);
  // Arms that address the same place hand that address on.
  if (auto TrueOrigin = addrOfOrigin(TrueOp))
    if (auto FalseOrigin = addrOfOrigin(FalseOp))
      if (*TrueOrigin == *FalseOrigin)
        AddrOfOrigins[Result] = *TrueOrigin;
  return Operand::createCopy(ResultPlace);
}

Operand BSCIRBuilder::VisitGNUNullExpr(GNUNullExpr *E) {
  LocalId Tmp = TheBody->addTemp(E->getType(), E->getExprLoc());
  Place TmpPlace(Tmp, E->getType(), E->getExprLoc());
  emit(Statement::createAssign(TmpPlace, Rvalue::createNullPtr(E->getType()),
                               inSafeZone(), E, E->getExprLoc()));
  return Operand::createCopy(TmpPlace);
}

Operand BSCIRBuilder::VisitCXXNullPtrLiteralExpr(CXXNullPtrLiteralExpr *E) {
  // nullptr is a zero constant — no temp needed.
  return Operand::createConstant(
      APValue(llvm::APSInt(llvm::APInt(1, 0), /*isUnsigned=*/false)),
      E->getType());
}

Operand BSCIRBuilder::VisitStmtExpr(StmtExpr *SE) {
  const CompoundStmt *CS = SE->getSubStmt();

  // Copy the block's value out before its own locals go dead.
  LocalId Result = TheBody->addTemp(SE->getType(), SE->getExprLoc());
  Place ResultPlace(Result, SE->getType(), SE->getExprLoc());

  ScopeStack.push_back({});

  // The value is the statement a statement expression yields, which skips
  // trailing null statements and reaches through labels and attributes.
  const Stmt *ResultStmt = CS->body_empty() ? nullptr : CS->getStmtExprResult();

  for (const Stmt *S : CS->body()) {
    if (S != ResultStmt) {
      lowerStmt(S);
      continue;
    }
    const Stmt *Value = ResultStmt;
    // A zone written on the result statement covers its value.
    unsigned ZoneDepth = SafeZoneStack.size();
    while (!isa<Expr>(Value)) {
      if (const auto *LS = dyn_cast<LabelStmt>(Value)) {
        enterLabelBlock(LS);
        Value = LS->getSubStmt();
      } else if (const auto *AS = dyn_cast<AttributedStmt>(Value)) {
        SafeZoneSpecifier Zone = SafeZoneAttr::getSafeZoneSpec(AS);
        if (Zone != SZ_None)
          SafeZoneStack.push_back(Zone == SZ_Safe);
        Value = AS->getSubStmt();
      } else {
        break;
      }
    }
    if (const auto *ValueExpr = dyn_cast<Expr>(Value)) {
      Operand Op = lowerToOperand(ValueExpr);
      if (!SE->getType()->isVoidType())
        emit(Statement::createAssign(ResultPlace, Rvalue::createUse(Op),
                                     inSafeZone(), SE, SE->getExprLoc()));
    } else {
      lowerStmt(Value);
    }
    SafeZoneStack.truncate(ZoneDepth);
  }

  emitScopeExit(CS->getRBracLoc());

  return Operand::createCopy(ResultPlace);
}

Operand BSCIRBuilder::VisitAwaitExpr(AwaitExpr *AE) {
  Operand Sub = lowerToOperand(AE->getSubExpr());
  LocalId Tmp = TheBody->addTemp(AE->getType(), AE->getExprLoc());
  Place TmpPlace(Tmp, AE->getType(), AE->getExprLoc());
  emit(Statement::createAssign(TmpPlace, Rvalue::createUse(Sub),
                               inSafeZone(), AE, AE->getExprLoc()));
  return Operand::createCopy(TmpPlace);
}

Operand BSCIRBuilder::VisitStmt(Stmt *S) {
  if (S)
    emit(Statement::createNop(inSafeZone(), S->getBeginLoc()));
  return Operand::createConstant(APValue(), Ctx.VoidTy);
}

//===----------------------------------------------------------------------===//
// Label Pre-scan
//===----------------------------------------------------------------------===//

/// Walk the AST before lowering to record the scope depth of every label.
/// This mirrors the scope-push behavior of lowerCompoundStmt, lowerForStmt,
/// and lowerSwitchStmt so that forward gotos can compute the correct
/// StorageDead cleanup depth instead of falling back to 0.
void BSCIRBuilder::prescanLabels(const Stmt *S, unsigned Depth) {
  if (!S)
    return;

  if (const auto *CS = dyn_cast<CompoundStmt>(S)) {
    unsigned Inner = Depth + 1;
    for (const Stmt *Child : CS->body())
      prescanLabels(Child, Inner);
    return;
  }

  if (const auto *LS = dyn_cast<LabelStmt>(S)) {
    LabelScopeDepth[LS->getDecl()] = Depth;
    prescanLabels(LS->getSubStmt(), Depth);
    return;
  }

  if (const auto *FS = dyn_cast<ForStmt>(S)) {
    unsigned ForDepth = Depth;
    // ForStmt pushes an extra scope when the init clause is a DeclStmt.
    if (isa_and_nonnull<DeclStmt>(FS->getInit()))
      ++ForDepth;
    prescanLabels(FS->getInit(), ForDepth);
    prescanLabels(FS->getCond(), ForDepth);
    prescanLabels(FS->getInc(), ForDepth);
    prescanLabels(FS->getBody(), ForDepth);
    return;
  }

  if (const auto *SS = dyn_cast<SwitchStmt>(S)) {
    // SwitchStmt pushes one scope for the body; a compound body shares it.
    prescanLabels(SS->getCond(), Depth);
    SmallVector<bool, 2> Zones;
    const Stmt *Body = peelSafeZones(SS->getBody(), Zones);
    if (const auto *CS = dyn_cast_or_null<CompoundStmt>(Body)) {
      for (const Stmt *Child : CS->body())
        prescanLabels(Child, Depth + 1);
    } else {
      prescanLabels(Body, Depth + 1);
    }
    return;
  }

  // Default: recurse into all children at the same depth.
  for (const Stmt *Child : S->children())
    prescanLabels(Child, Depth);
}

//===----------------------------------------------------------------------===//
// Main Build Entry Point
//===----------------------------------------------------------------------===//

std::unique_ptr<Body> BSCIRBuilder::build() {
  // Create return slot and parameter locals
  lowerParams();

  // Create entry block (bb0) — first real code goes here
  BasicBlockId EntryBB = TheBody->addBlock();
  CurrentBlock = EntryBB;

  // Create return block (will be populated at end)
  ReturnBlock = TheBody->addBlock();

  // Pre-scan to record scope depths of all labels before lowering.
  // This lets forward gotos emit correct StorageDead cleanup.
  const Stmt *FnBody = FD.getBody();
  if (FnBody)
    prescanLabels(FnBody, 0);

  // Lower the function body recursively
  if (FnBody)
    lowerStmt(FnBody);

  // If current block hasn't been terminated (implicit return for void
  // functions), emit owned parameter drops and goto return block.
  if (TheBody->getBlock(CurrentBlock).Term.K == Terminator::Unreachable) {
    SourceLocation EndLoc = FnBody ? FnBody->getEndLoc() : FD.getEndLoc();
    SmallVector<LocalId, 4> ParamLocals;
    for (unsigned I = TheBody->NumParams; I >= 1; --I)
      ParamLocals.push_back(LocalId{I});
    emitLocalsCleanup(ParamLocals, EndLoc, CleanupKind::DropOnly);
    setTerminator(Terminator::createGoto(ReturnBlock, inSafeZone()));
  }

  // Set return block terminator
  switchToBlock(ReturnBlock);
  setTerminator(Terminator::createReturn(inSafeZone()));

  // Simplify: collapse goto chains, merge blocks, remove dead blocks
  TheBody->simplify();

  // Compute predecessor map
  TheBody->computePredecessors();

  // Record total number of region variables for borrow checker.
  TheBody->NumRegions = NextRegionId - 1;

  return std::move(TheBody);
}

#endif // ENABLE_BSC
