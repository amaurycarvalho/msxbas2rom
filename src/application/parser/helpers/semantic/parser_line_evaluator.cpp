#include "parser_line_evaluator.h"

#include "action_node.h"
#include "assignment_evaluator.h"
#include "expression_evaluator.h"
#include "include_loader.h"
#include "lexeme.h"
#include "lexer_line_evaluator.h"
#include "logger.h"
#include "parser_context.h"
#include "parser_statement_strategy_factory.h"
#include "source_resolver.h"
#include "tag_node.h"

ParserLineEvaluator::ParserLineEvaluator(
    shared_ptr<ParserContext> context,
    shared_ptr<ExpressionEvaluator> expressionEvaluator,
    shared_ptr<AssignmentEvaluator> assignmentEvaluator,
    shared_ptr<ParserStatementStrategyFactory> strategyFactory)
    : contextRef(context),
      exprEval(expressionEvaluator),
      assignEval(assignmentEvaluator),
      statementStrategyFactory(strategyFactory) {
  includeLoader.reset(new IncludeLoader(this));
}

ParserLineEvaluator::~ParserLineEvaluator() = default;

bool ParserLineEvaluator::evaluateLine(
    shared_ptr<LexerLineEvaluator> lexerLine) {
  auto ctx = contextRef.lock();
  if (!ctx) return false;
  shared_ptr<Lexeme> lexeme = lexerLine->getFirstLexeme();
  shared_ptr<LexerLineEvaluator> phrase = make_shared<LexerLineEvaluator>();
  int if_count = 0;

  ctx->getErrorLine() = lexerLine;
  ctx->getActionRoot() = 0;

  if (lexeme) {
    lexeme = ctx->coalesceSymbols(lexeme);

    if (lexeme->isLiteralNumeric()) {
      auto tag = make_shared<TagNode>();  // register line number tag
      tag->name = lexeme->value;
      tag->value = tag->name;
      tag->lexerLine = lexerLine;
      tag->sourceFile = ctx->getCurrentFile();
      ctx->getTags().push_back(tag);
      ctx->getTag() = tag;

      while ((lexeme = lexerLine->getNextLexeme())) {
        lexeme = ctx->coalesceSymbols(lexeme);

        if (lexeme->isKeyword("IF")) {
          if_count++;
        }

        if (lexeme->isSeparator(":") && if_count == 0) {
          ctx->getActionRoot() = 0;
          if (phrase->getLexemeCount())
            if (!evaluatePhrase(phrase)) return false;
          phrase->clearLexemes();
          continue;

        } else if (lexeme->isOperator("'")) {
          break;

        } else {
          phrase->addLexeme(lexeme);
        }
      }

      if (phrase->getLexemeCount()) {
        ctx->getActionRoot() = 0;
        if (!evaluatePhrase(phrase)) return false;
      }

    } else if (lexeme->type == Lexeme::type_keyword) {
      if (lexeme->value == "FILE" || lexeme->value == "TEXT") {
        ctx->getResourceCount()++;

        auto tag = make_shared<TagNode>();  // register line number tag
        tag->name = "DIRECTIVE";
        tag->value = tag->name;
        tag->lexerLine = lexerLine;
        tag->sourceFile = ctx->getCurrentFile();
        ctx->getTags().push_back(tag);
        ctx->getTag() = tag;

        auto action = make_shared<ActionNode>(lexeme);
        ctx->pushActionRoot(action);

        lexeme = lexerLine->getNextLexeme();
        if (lexeme) ctx->pushActionFromLexeme(lexeme);

        ctx->popActionRoot();

      } else if (lexeme->value == "INCLUDE") {
        if ((lexeme = lexerLine->getNextLexeme())) {
          if (lexeme->type == Lexeme::type_literal &&
              lexeme->subtype == Lexeme::subtype_string) {
            if (!includeLoader->load(lexeme, lexerLine)) {
              ctx->getLogger()->error(
                  "INCLUDE file not found or with content syntax error");
              return false;
            }

          } else {
            ctx->getLogger()->error("Invalid parameter in INCLUDE keyword");
            return false;
          }
        }
      }
    }
  }

  return true;
}

bool ParserLineEvaluator::evaluatePhrase(shared_ptr<LexerLineContext> phrase) {
  auto ctx = contextRef.lock();
  if (!ctx) return false;
  shared_ptr<Lexeme> lexeme = phrase->getFirstLexeme();

  if (lexeme) {
    lexeme = ctx->coalesceSymbols(lexeme);

    if (lexeme->type == Lexeme::type_identifier ||
        (lexeme->type == Lexeme::type_keyword &&
         lexeme->subtype == Lexeme::subtype_function &&
         lexeme->value != "STRIG")) {
      phrase->setLexemeBOF();
      return assignEval->evaluate(phrase);
    } else if (lexeme->type == Lexeme::type_keyword) {
      return evaluateStatement(phrase);
    } else if (lexeme->isOperator("'")) {
      return evaluateStatement(phrase);
    } else if (lexeme->isOperator("_")) {
      return evaluateStatement(phrase);
    }
  }

  ctx->getLogger()->error("Invalid keyword/identifier");
  return false;
}

bool ParserLineEvaluator::evaluateStatement(
    shared_ptr<LexerLineContext> statement) {
  auto ctx = contextRef.lock();
  if (!ctx) return false;
  shared_ptr<Lexeme> lexeme;
  IParserStatementStrategy* strategy;
  shared_ptr<ActionNode> actionSaved = ctx->getActionRoot();
  unsigned int actionCount = ctx->getActionStack().size();
  bool result = true;

  lexeme = statement->getFirstLexeme();

  if (lexeme) {
    lexeme = ctx->coalesceSymbols(lexeme);

    auto action = make_shared<ActionNode>(lexeme);
    ctx->pushActionRoot(action);

    strategy = statementStrategyFactory->getStrategyByKeyword(lexeme->value);
    if (strategy) {
      result = strategy->execute(ctx, statement, lexeme);
      if (lexeme->value == "IF") return result;
    } else {
      ctx->getLogger()->error("Invalid keyword / identifier");
      result = false;
    }

    ctx->popActionRoot();
  }

  while (ctx->getActionStack().size() > actionCount) ctx->getActionStack().pop();

  ctx->getActionRoot() = actionSaved;

  return result;
}

shared_ptr<ParserContext> ParserLineEvaluator::getContext() {
  return contextRef.lock();
}

void ParserLineEvaluator::setContext(shared_ptr<ParserContext> context) {
  contextRef = context;
}

void ParserLineEvaluator::setSourceResolver(
    shared_ptr<SourceResolver> resolver) {
  includeLoader->setSourceResolver(resolver);
}
