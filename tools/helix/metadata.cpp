//  Copyright (c) 2026 Divyanshi Talreja
//
//  SPDX-License-Identifier: BSL-1.0
//  Distributed under the Boost Software License, Version 1.0. (See accompanying
//  file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

#include <clang/AST/ASTConsumer.h>
#include <clang/AST/ExprCXX.h>
#include <clang/ASTMatchers/ASTMatchFinder.h>
#include <clang/Frontend/CompilerInstance.h>
#include <clang/Frontend/FrontendPluginRegistry.h>
#include <llvm/Support/JSON.h>
#include <llvm/Support/raw_ostream.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
    namespace ast = clang::ast_matchers;

    std::optional<unsigned> arithmetic_ops(clang::Expr const& expr)
    {
        auto const* node = expr.IgnoreParenImpCasts();
        if (llvm::isa<clang::IntegerLiteral, clang::FloatingLiteral>(node))
            return 0;
        if (auto const* ref = llvm::dyn_cast<clang::DeclRefExpr>(node))
        {
            if (llvm::isa<clang::ParmVarDecl>(ref->getDecl()))
                return 0;
        }
        auto const* op = llvm::dyn_cast<clang::BinaryOperator>(node);
        if (op == nullptr)
            return std::nullopt;
        switch (op->getOpcode())
        {
        case clang::BO_Add:
        case clang::BO_AddAssign:
        case clang::BO_Sub:
        case clang::BO_SubAssign:
        case clang::BO_Mul:
        case clang::BO_MulAssign:
            break;
        default:
            return std::nullopt;
        }
        auto lhs = arithmetic_ops(*op->getLHS());
        auto rhs = arithmetic_ops(*op->getRHS());
        if (lhs && rhs)
            return *lhs + *rhs + 1;
        return std::nullopt;
    }

    std::optional<unsigned> lambda_ops(clang::Expr const& callable)
    {
        auto const* lambda =
            llvm::dyn_cast<clang::LambdaExpr>(callable.IgnoreImplicit());
        if (!lambda)
            return std::nullopt;
        auto const* body =
            llvm::dyn_cast<clang::CompoundStmt>(lambda->getBody());
        if (!body || body->size() != 1)
            return std::nullopt;
        auto const* stmt = body->body_front();
        if (auto const* ret = llvm::dyn_cast<clang::ReturnStmt>(stmt))
            stmt = ret->getRetValue();
        if (auto const* expr = llvm::dyn_cast_or_null<clang::Expr>(stmt))
            return arithmetic_ops(*expr);
        return std::nullopt;
    }

    class metadata_consumer final
      : public clang::ASTConsumer
      , public ast::MatchFinder::MatchCallback
    {
        ast::MatchFinder finder_;

    public:
        metadata_consumer()
        {
            using namespace clang::ast_matchers;
            auto algorithm =
                varDecl(hasAnyName("::hpx::for_each", "::hpx::transform"))
                    .bind("algorithm");
            auto policy = varDecl(hasName("::hpx::execution::par"));
            auto parallel = ignoringParenImpCasts(declRefExpr(to(policy)));
            auto with_parameters = cxxMemberCallExpr(
                callee(cxxMethodDecl(hasName("with"))), on(parallel));
            finder_.addMatcher(
                cxxOperatorCallExpr(isExpansionInMainFile(),
                    hasOverloadedOperatorName("()"),
                    hasArgument(
                        0, ignoringParenImpCasts(declRefExpr(to(algorithm)))),
                    hasArgument(1,
                        ignoringImplicit(
                            expr(anyOf(parallel, with_parameters)))))
                    .bind("call"),
                this);
        }

        void HandleTranslationUnit(clang::ASTContext& context) override
        {
            finder_.matchAST(context);
        }

        void run(ast::MatchFinder::MatchResult const& match) override
        {
            auto const* call =
                match.Nodes.getNodeAs<clang::CXXOperatorCallExpr>("call");
            auto name =
                match.Nodes.getNodeAs<clang::VarDecl>("algorithm")->getName();
            if (call->getNumArgs() != (name == "for_each" ? 5u : 6u))
                return;
            auto const count =
                lambda_ops(*call->getArg(call->getNumArgs() - 1));
            auto const loc =
                match.SourceManager->getPresumedLoc(call->getBeginLoc());
            if (!loc.isValid())
                return;
            llvm::json::Object record{{"schema", 1}, {"algorithm", name},
                {"file", loc.getFilename()}, {"line", loc.getLine()},
                {"column", loc.getColumn()},
                {"arithmetic_ops",
                    count ? llvm::json::Value(*count) :
                            llvm::json::Value(nullptr)}};
            llvm::outs() << llvm::json::Value(std::move(record)) << '\n';
        }
    };

    class metadata_action final : public clang::PluginASTAction
    {
        std::unique_ptr<clang::ASTConsumer> CreateASTConsumer(
            clang::CompilerInstance&, llvm::StringRef) override
        {
            return std::make_unique<metadata_consumer>();
        }

        bool ParseArgs(clang::CompilerInstance const&,
            std::vector<std::string> const& args) override
        {
            return args.empty();
        }

        ActionType getActionType() override
        {
            return AddAfterMainAction;
        }
    };

    clang::FrontendPluginRegistry::Add<metadata_action> registration(
        "helix-metadata", "emit arithmetic metadata for HPX algorithm calls");
}    // namespace
