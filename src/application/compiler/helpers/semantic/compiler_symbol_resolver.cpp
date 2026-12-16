/***
 * @file compiler_symbol_resolver.cpp
 * @brief Compiler symbol resolver
 * @author Amaury Carvalho (2019-2026)
 */

#include "compiler_symbol_resolver.h"

#include "code_node.h"
#include "compiler_code_helper.h"
#include "compiler_context.h"
#include "compiler_fixup_resolver.h"
#include "compiler_hooks.h"
#include "fix_node.h"
#include "lexeme.h"
#include "lexer_line_context.h"
#include "parser.h"
#include "symbol_export_context.h"
#include "symbol_manager.h"
#include "symbol_node.h"
#include "tag_node.h"

shared_ptr<SymbolNode> CompilerSymbolResolver::getSymbol(
    shared_ptr<Lexeme> lexeme) {
  auto context = contextRef.lock();
  if (!context) return nullptr;
  unsigned int i, t = context->getSymbols().size();
  bool found = false;
  shared_ptr<SymbolNode> symbol;

  for (i = 0; i < t; i++) {
    symbol = context->getSymbols()[i];
    if (symbol->lexeme) {
      if (symbol->lexeme->type == lexeme->type &&
          symbol->lexeme->subtype == lexeme->subtype &&
          symbol->lexeme->name == lexeme->name &&
          symbol->lexeme->value == lexeme->value) {
        found = true;
        break;
      }
    }
  }

  if (!found) symbol = 0;

  return symbol;
}

shared_ptr<SymbolNode> CompilerSymbolResolver::addSymbol(
    shared_ptr<Lexeme> lexeme) {
  auto context = contextRef.lock();
  if (!context) return nullptr;
  shared_ptr<SymbolNode> symbol = getSymbol(lexeme);

  if (!symbol) {
    symbol = make_shared<SymbolNode>();
    symbol->lexeme = lexeme;
    symbol->tag = 0;
    symbol->address = 0;
    context->getSymbols().push_back(symbol);
  }

  return symbol;
}

shared_ptr<SymbolNode> CompilerSymbolResolver::getSymbol(
    shared_ptr<TagNode> tag) {
  auto context = contextRef.lock();
  if (!context) return nullptr;
  unsigned int i, t = context->getSymbols().size();
  bool found = false;
  shared_ptr<SymbolNode> symbol;

  for (i = 0; i < t; i++) {
    symbol = context->getSymbols()[i];
    if (symbol->tag) {
      if (symbol->tag->name == tag->name) {
        found = true;
        break;
      }
    }
  }

  if (!found) symbol = 0;

  return symbol;
}

shared_ptr<SymbolNode> CompilerSymbolResolver::addSymbol(
    shared_ptr<TagNode> tag) {
  auto context = contextRef.lock();
  if (!context) return nullptr;
  shared_ptr<SymbolNode> symbol = getSymbol(tag);

  if (!symbol) {
    symbol = make_shared<SymbolNode>();
    symbol->lexeme = 0;
    symbol->tag = tag;
    symbol->address = 0;
    context->getSymbols().push_back(symbol);
  }

  return symbol;
}

shared_ptr<SymbolNode> CompilerSymbolResolver::addSymbol(string line) {
  auto context = contextRef.lock();
  if (!context) return nullptr;
  unsigned int i, t = context->getSymbols().size();
  bool found = false;
  shared_ptr<SymbolNode> symbol;
  shared_ptr<TagNode> tag;

  for (i = 0; i < t; i++) {
    symbol = context->getSymbols()[i];
    if (symbol->tag) {
      if (symbol->tag->name == line) {
        found = true;
        break;
      }
    }
  }

  if (!found) {
    tag = make_shared<TagNode>();
    tag->name = line;
    if (context->getCurrentTag()) {
      tag->value = context->getCurrentTag()->name;
      tag->lexerLine = context->getCurrentTag()->lexerLine;
    } else {
      tag->value = "SUPPORT_ROUTINE";
      tag->lexerLine = nullptr;
    }
    symbol = addSymbol(tag);
  }

  return symbol;
}

void CompilerSymbolResolver::addSupportSymbols() {
  auto context = contextRef.lock();
  if (!context) return;
  auto& cpu = *context->getCpu();
  // IO REDIRECT FUNCTION
  if (context->getIoRedirectMark()) {
    context->getIoRedirectMark()->aimHere();
    // ld a, l  ; io number
    cpu.addLdAL();
    // ld hl, fake empty line
    cpu.addLdHL(def_ENDPRG);
    // ld ix, IOREDIRECT     ; in: a = i/o number
    cpu.addLdIX(def_IOREDIRECT);
    // call CALBAS
    cpu.addCall(def_CALBAS);
    // ei
    cpu.addEI();
    // ret
    cpu.addRet();
  }

  // IO SCREEN FUNCTION
  if (context->getIoScreenMark()) {
    context->getIoScreenMark()->aimHere();
    // ld hl, fake empty line
    cpu.addLdHL(def_ENDPRG);
    // ld ix, IOTOSCREEN
    cpu.addLdIX(def_IOTOSCREEN);
    // call CALBAS
    cpu.addCall(def_CALBAS);
    // ei
    cpu.addEI();
    // ret
    cpu.addRet();
  }

  // DRAW STATEMENT - in: hl (pointer to string)
  if (context->getDrawStmtMark()) {
    context->getDrawStmtMark()->aimHere();
    // ld a, (SCRMOD)
    cpu.addLdAii(def_SCRMOD);
    // cp 2
    cpu.addCp(0x02);
    // ret c                    ; return if text mode
    cpu.addRetC();

    // push hl
    cpu.addPushHL();

    context->getCodeHelper()->addEnableBasicSlot();

    // pop hl
    cpu.addPopHL();

    // xor a
    cpu.addXorA();
    // ld bc, disable basic slot
    if (context->getDisableRomBasicMark())
      context->getFixupResolver()->addFix(context->getDisableRomBasicMark()->symbol);
    else
      context->getDisableRomBasicMark() = context->getFixupResolver()->addMark();
    cpu.addLdBC(0x0000);
    // push bc
    cpu.addPushBC();
    // ld bc, 0
    cpu.addLdBC(0x0000);
    // push bc
    cpu.addPushBC();
    // push bc
    cpu.addPushBC();
    // push bc
    cpu.addPushBC();
    // ld de, 0x5D83
    cpu.addLdDE(0x5D83);
    // ld (0xFCBB), a   ; DRWFLG
    cpu.addLdiiA(0xFCBB);
    // ld (0xF958), a   ; MCLFLG
    cpu.addLdiiA(0xF958);
    // ld (0xF956), de  ; MCLTAB
    cpu.addLdiiDE(0xF956);
    // ld a, (hl)
    cpu.addLdAiHL();
    // inc hl
    cpu.addIncHL();
    // ld (0xFB3B), a   ; MCLLEN
    cpu.addLdiiA(0xFB3B);
    // jp 0x5691    ; DRAW subroutine = 0x568C+5  (main routine hook address =
    // 0x39A8)
    cpu.addJp(0x5691);
  }

  // ENABLE BASIC SLOT FUNCTION
  if (context->getEnableRomBasicMark()) {
    context->getEnableRomBasicMark()->aimHere();
    // ld a, (EXPTBL)
    cpu.addLdAii(def_EXPTBL);
    // jr $+4            ; jump to disable code
    cpu.addJr(0x03);
  }

  // DISABLE BASIC SLOT FUNCTION
  if (context->getDisableRomBasicMark()) {
    context->getDisableRomBasicMark()->aimHere();
    // ld a, (SLTSTR)
    cpu.addLdAii(def_SLTSTR);
    // ld h,040h        ; <--- enable jump to here
    cpu.addLdH(0x40);
    // call ENASLT		; Select the ROM on page 4000h
    cpu.addCall(def_ENASLT);
    // ei
    cpu.addEI();
    // ret
    cpu.addRet();
  }
}

void CompilerSymbolResolver::clearSymbols() {
  auto context = contextRef.lock();
  if (!context) return;
  context->clear();
}

int CompilerSymbolResolver::saveSymbols() {
  auto context = contextRef.lock();
  if (!context) return 0;
  auto& cpu = *context->getCpu();
  unsigned int i, t = context->getSymbols().size();
  shared_ptr<SymbolNode> symbol;
  shared_ptr<CodeNode> codeItem;
  shared_ptr<Lexeme> lexeme;
  char* s;
  int length = 0, var_size = 0, literal_count = 0;

  for (i = 0; i < t; i++) {
    if ((symbol = context->getSymbols()[i])) {
      if ((lexeme = symbol->lexeme)) {
        if (lexeme->isAbstract) continue;

        if (lexeme->type == Lexeme::type_literal) {
          symbol->address = cpu.context->getCodePointer();

          // string constant or binary data
          if (lexeme->subtype == Lexeme::subtype_string ||
              lexeme->subtype == Lexeme::subtype_binary_data ||
              lexeme->subtype == Lexeme::subtype_integer_data) {
            int k, tt = lexeme->value.size();

            codeItem = make_shared<CodeNode>();
            codeItem->name = "LIT_" + to_string(literal_count);
            codeItem->start = cpu.context->getCodePointer();

            literal_count++;

            s = (char*)lexeme->value.c_str();

            if (lexeme->subtype == Lexeme::subtype_string) {
              if (tt) {
                // strip quotes

                if (s[tt - 1] == '"') tt--;
                if (s[0] == '"') {
                  s++;
                  tt--;
                }

                if (tt < 0) tt = 0;
              }
            }

            if (lexeme->subtype == Lexeme::subtype_integer_data) {
              k = atoi(s);
              cpu.addWord(k);
            } else {
              cpu.addByte(tt);

              for (k = 0; k < tt; k++) {
                cpu.addByte(s[k]);
              }
            }

            codeItem->length = cpu.context->getCodePointer() - codeItem->start;
            codeItem->is_code = false;
            codeItem->debug = true;
            context->getSymbolManager()->context->getCodeList().push_back(codeItem);

            length += codeItem->length;
          }

        } else if (lexeme->type == Lexeme::type_identifier) {
          codeItem = make_shared<CodeNode>();
          codeItem->name = "VAR_" + lexeme->value;
          codeItem->start = cpu.context->getRamPointer();
          codeItem->addr_within_segm =
              cpu.context->getRamPage() + cpu.context->getRamPointer();
          codeItem->is_code = false;
          codeItem->debug = true;
          codeItem->lexeme = lexeme;
          context->getSymbolManager()->context->getDataList().push_back(codeItem);

          var_size = 0;

          symbol->address = cpu.context->getRamPointer();

          // string variable
          if (lexeme->subtype == Lexeme::subtype_string) {
            var_size = 256;

            // integer variable
          } else if (lexeme->subtype == Lexeme::subtype_numeric) {
            var_size = 2;

            // double variable
          } else if (lexeme->subtype == Lexeme::subtype_double_decimal) {
            var_size = 3;

            // single variable
          } else if (lexeme->subtype == Lexeme::subtype_single_decimal) {
            var_size = 3;
          }

          if (lexeme->isArray) {
            var_size = lexeme->array_size;
            if (!var_size) {
              context->syntaxError("Array [" + lexeme->value +
                                   "] declaration is missing");
            }
          }

          codeItem->length = var_size;

          cpu.context->getRamSize() += var_size;
          cpu.context->getRamPointer() += var_size;

          if (cpu.context->getRamSize() > def_RAM_SIZE) {
            context->syntaxError("Not enough memory to variables [" +
                                 to_string(cpu.context->getRamSize()) +
                                 "bytes occupied from RAM]");
          }
        }
      }
    }
  }

  context->getTempStrMark()->address = cpu.context->getRamPointer();

  var_size = (256 * 5);  // temporary strings
  cpu.context->getRamSize() += var_size;
  cpu.context->getRamPointer() += var_size;

  if (context->getParser()->getHasFont()) {
    cpu.context->getRamSize() += def_RAM_BUFSIZ;
    cpu.context->getRamPointer() += def_RAM_BUFSIZ;
  }

  context->getHeapMark()->address = cpu.context->getRamPointer();

  return length;
}

CompilerSymbolResolver::CompilerSymbolResolver(
    shared_ptr<CompilerContext> context)
    : contextRef(context) {}

CompilerSymbolResolver::~CompilerSymbolResolver() = default;
