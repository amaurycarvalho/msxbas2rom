/***
 * @file test_context_lifecycle.cpp
 * @brief Compiler and parser context lifecycle unit testing
 */

// NOLINTBEGIN

#include <memory>

#include "compiler_code_optimizer.h"
#include "compiler_context.h"
#include "doctest/doctest.h"
#include "expression_evaluator.h"
#include "parser_context.h"
#include "parser_line_evaluator.h"
#include "parser_statement_strategy_factory.h"
#include "test_support.h"

using namespace std;

TEST_SUITE("ContextLifecycle") {
  TEST_CASE("CompilerContext expires after owner release") {
    weak_ptr<CompilerContext> weakContext;
    shared_ptr<CompilerCodeOptimizer> optimizer;

    {
      auto context = makeTestCompilerContext();
      context->setHelpers(context);
      weakContext = context;
      optimizer = context->getCodeOptimizer();

      CHECK_FALSE(weakContext.expired());
      CHECK(optimizer->getKernelCallAddr(0x1234) == 0x1234);
    }

    CHECK(weakContext.expired());
    CHECK(optimizer->getKernelCallAddr(0x1234) == 0x1234);
  }

  TEST_CASE("ParserContext expires after owner release") {
    weak_ptr<ParserContext> weakContext;
    shared_ptr<ExpressionEvaluator> expressionEvaluator;
    shared_ptr<ParserLineEvaluator> lineEvaluator;
    bool expressionContextMatches = false;
    bool lineContextMatches = false;

    {
      auto context = make_shared<ParserContext>();
      auto factory = make_shared<ParserStatementStrategyFactory>();
      context->setHelpers(context, factory);
      weakContext = context;
      expressionEvaluator = context->getExprEval();
      lineEvaluator = context->getLineEval();

      CHECK_FALSE(weakContext.expired());
      expressionContextMatches =
          expressionEvaluator->getContext().get() == context.get();
      lineContextMatches = lineEvaluator->getContext().get() == context.get();
      CHECK(expressionContextMatches);
      CHECK(lineContextMatches);
    }

    CHECK(weakContext.expired());
    CHECK(expressionEvaluator->getContext().use_count() == 0);
    CHECK(lineEvaluator->getContext().use_count() == 0);
  }
}

// NOLINTEND
