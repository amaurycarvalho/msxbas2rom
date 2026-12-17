#ifndef PARSER_LINE_EVALUATOR_H_INCLUDED
#define PARSER_LINE_EVALUATOR_H_INCLUDED

#include <memory>

class ParserContext;
class LexerLineEvaluator;
class LexerLineContext;
class ParserStatementStrategyFactory;
class ExpressionEvaluator;
class AssignmentEvaluator;
class IncludeLoader;
class SourceResolver;

using namespace std;

class ParserLineEvaluator {
 public:
  ParserLineEvaluator(
      shared_ptr<ParserContext> context,
      shared_ptr<ExpressionEvaluator> expressionEvaluator,
      shared_ptr<AssignmentEvaluator> assignmentEvaluator,
      shared_ptr<ParserStatementStrategyFactory> strategyFactory);
  ~ParserLineEvaluator();

  bool evaluateLine(shared_ptr<LexerLineEvaluator> lexerLine);
  bool evaluatePhrase(shared_ptr<LexerLineContext> phrase);
  bool evaluateStatement(shared_ptr<LexerLineContext> statement);

  shared_ptr<ParserContext> getContext();
  void setContext(shared_ptr<ParserContext> context);
  void setSourceResolver(shared_ptr<SourceResolver> resolver);

 private:
  weak_ptr<ParserContext> contextRef;
  shared_ptr<ExpressionEvaluator> exprEval;
  shared_ptr<AssignmentEvaluator> assignEval;
  shared_ptr<ParserStatementStrategyFactory> statementStrategyFactory;
  unique_ptr<IncludeLoader> includeLoader;
};

#endif  // PARSER_LINE_EVALUATOR_H_INCLUDED
