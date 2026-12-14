#pragma once
#include "kn/ast.h"
#include "kn/lexer.h"
#include "kn/source.h"

// Call-site context disambiguates Expand from a variable, member or
// function named Expand. Keep parser and editor lookahead identical.
static inline int kn_starts_expansion_operand(TokenType token)
{
    return token == TOK_ID || token == TOK_THIS || token == TOK_BASE || token == TOK_AWAIT ||
           token == TOK_NEW || token == TOK_DEFAULT || token == TOK_LBRACE || token == TOK_NUMBER ||
           token == TOK_STRING || token == TOK_CHAR_LIT || token == TOK_TRUE || token == TOK_FALSE ||
           token == TOK_NULL;
}

void parse_program(const KnSource *src, MetaList *metas, FuncList *funcs, ImportList *imports, ClassList *classes,
                   InterfaceList *interfaces, StructList *structs, EnumList *enums, StmtList *globals);


// Discovery indexes imports first. Finish the program-wide template worklist
// after all reachable source files (including package sources) are present.
typedef struct KnTemplateBatch KnTemplateBatch;
void kn_parse_unit(KnTemplateBatch **pending, const KnSource *src, MetaList *metas, FuncList *funcs,
                   ImportList *imports, ClassList *classes, InterfaceList *interfaces, StructList *structs,
                   EnumList *enums, StmtList *globals);
void kn_parse_instances(KnTemplateBatch *pending, MetaList *metas, FuncList *funcs, ClassList *classes,
                        InterfaceList *interfaces, StructList *structs, EnumList *enums, StmtList *globals);

// Semantic specialization requests are keyed by the resolved declaration
// and argument types. The token materializer never guesses a receiver.
int kn_template_revision(KnTemplateBatch *batch);
int kn_template_signature(KnTemplateBatch *batch, const char *unit, const char *owner, const char *name);
const char *kn_template_demand(KnTemplateBatch *batch, const KnSource *src, const char *unit,
                               const char *owner, const char *name, const NameList *names,
                               const ExprList *arguments, const char **actual, int count, int explicit_args, int line, int col);
