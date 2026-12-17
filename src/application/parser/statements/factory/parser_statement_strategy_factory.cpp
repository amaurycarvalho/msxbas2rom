#include "parser_statement_strategy_factory.h"

ParserStatementStrategyFactory::ParserStatementStrategyFactory() {
  strategies["REM"] = &noopStrategy;
  strategies["CLS"] = &noopStrategy;
  strategies["END"] = &noopStrategy;
  strategies["BEEP"] = &noopStrategy;
  strategies["RANDOMIZE"] = &noopStrategy;
  strategies["'"] = &noopStrategy;

  strategies["WIDTH"] = &genericStrategy;
  strategies["CLEAR"] = &genericStrategy;
  strategies["ERASE"] = &genericStrategy;
  strategies["LOCATE"] = &genericStrategy;
  strategies["DRAW"] = &genericStrategy;
  strategies["GOTO"] = &genericStrategy;
  strategies["GOSUB"] = &genericStrategy;
  strategies["RETURN"] = &genericStrategy;
  strategies["SOUND"] = &genericStrategy;
  strategies["RESTORE"] = &genericStrategy;
  strategies["RESUME"] = &genericStrategy;
  strategies["READ"] = &genericStrategy;
  strategies["IREAD"] = &genericStrategy;
  strategies["IRESTORE"] = &genericStrategy;
  strategies["POKE"] = &genericStrategy;
  strategies["IPOKE"] = &genericStrategy;
  strategies["VPOKE"] = &genericStrategy;
  strategies["OUT"] = &genericStrategy;
  strategies["SWAP"] = &genericStrategy;
  strategies["WAIT"] = &genericStrategy;
  strategies["SEED"] = &genericStrategy;
  strategies["BLOAD"] = &genericStrategy;
  strategies["PLAY"] = &genericStrategy;

  strategies["LET"] = &letStrategy;
  strategies["DIM"] = &dimStrategy;
  strategies["REDIM"] = &dimStrategy;
  strategies["PRINT"] = &printStrategy;
  strategies["?"] = &printStrategy;
  strategies["INPUT"] = &inputStrategy;
  strategies["DATA"] = &dataStrategy;
  strategies["IDATA"] = &idataStrategy;
  strategies["SCREEN"] = &screenStrategy;
  strategies["SPRITE"] = &spriteStrategy;
  strategies["BASE"] = &baseStrategy;
  strategies["VDP"] = &vdpStrategy;
  strategies["PUT"] = &putStrategy;
  strategies["TIME"] = &timeStrategy;
  strategies["SET"] = &setStrategy;
  strategies["GET"] = &getStrategy;
  strategies["ON"] = &onStrategy;
  strategies["INTERVAL"] = &onStrategy;
  strategies["STOP"] = &onStrategy;
  strategies["KEY"] = &onStrategy;
  strategies["STRIG"] = &onStrategy;
  strategies["COLOR"] = &colorStrategy;
  strategies["CMD"] = &cmdStrategy;
  strategies["OPEN"] = &openStrategy;
  strategies["CLOSE"] = &closeStrategy;
  strategies["MAXFILES"] = &maxfilesStrategy;
  strategies["CALL"] = &callStrategy;
  strategies["_"] = &callStrategy;
  strategies["DEF"] = &defStrategy;
  strategies["DEFINT"] = &defStrategy;
  strategies["DEFSTR"] = &defStrategy;
  strategies["DEFSNG"] = &defStrategy;
  strategies["DEFDBL"] = &defStrategy;
  strategies["IF"] = &ifStrategy;
  strategies["FOR"] = &forStrategy;
  strategies["NEXT"] = &nextStrategy;
  strategies["PSET"] = &graphicsStrategy;
  strategies["PRESET"] = &graphicsStrategy;
  strategies["LINE"] = &graphicsStrategy;
  strategies["CIRCLE"] = &graphicsStrategy;
  strategies["PAINT"] = &graphicsStrategy;
  strategies["COPY"] = &graphicsStrategy;
}

ParserStatementStrategyFactory::~ParserStatementStrategyFactory() = default;

IParserStatementStrategy* ParserStatementStrategyFactory::getStrategyByKeyword(
    const string& keyword) {
  map<string, IParserStatementStrategy*>::iterator it =
      strategies.find(keyword);
  if (it == strategies.end()) return nullptr;

  return it->second;
}

vector<string> ParserStatementStrategyFactory::keywords() const {
  vector<string> result;
  result.reserve(strategies.size());
  for (map<string, IParserStatementStrategy*>::const_iterator it =
           strategies.begin();
       it != strategies.end(); ++it) {
    result.push_back(it->first);
  }
  return result;
}

size_t ParserStatementStrategyFactory::size() const {
  return strategies.size();
}