%code requires {
  #include <memory>
  #include <string>
  #include <vector>

  class BaseAST;
}

%{

#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include "ast.hpp"

// 声明 lexer 函数和错误处理函数
int yylex();
void yyerror(std::unique_ptr<BaseAST> &ast, const char *s);

using namespace std;

%}

// 定义 parser 函数和错误处理函数的附加参数
// 我们需要返回一个字符串作为 AST, 所以我们把附加参数定义成字符串的智能指针
// 解析完成后, 我们要手动修改这个参数, 把它设置成解析得到的字符串
%parse-param { std::unique_ptr<BaseAST> &ast }

// yylval 的定义, 我们把它定义成了一个联合体 (union)
// 因为 token 的值有的是字符串指针, 有的是整数
// 之前我们在 lexer 中用到的 str_val 和 int_val 就是在这里被定义的
// 至于为什么要用字符串指针而不直接用 string 或者 unique_ptr<string>?
// 请自行 STFW 在 union 里写一个带析构函数的类会出现什么情况
%union {
  std::string *str_val;
  int int_val;
  BaseAST *ast_val;
  std::vector<BaseAST *> *block_items;
  std::vector<BaseAST *> *const_defs;
  std::vector<BaseAST *> *var_defs;
  std::vector<BaseAST *> *func_f_params;
  std::vector<BaseAST *> *func_r_params;
  std::vector<BaseAST *> *const_init_vals;
  std::vector<BaseAST *> *init_vals;
  std::vector<BaseAST *> *array_dims;
  std::vector<BaseAST *> *exps;  
}

// lexer 返回的所有 token 种类的声明
// 注意 IDENT 和 INT_CONST 会返回 token 的值, 分别对应 str_val 和 int_val
%token INT RETURN CONST IF ELSE WHILE BREAK CONTINUE VOID
%token <str_val> IDENT
%token <int_val> INT_CONST
%token LE GE EQ NE AND OR

// 非终结符的类型定义
%type <ast_val> CompUnit
%type <ast_val> TopLevel Block BlockItem FuncFParam
%type <ast_val> Stmt MatchedStmt OpenStmt
%type <ast_val> Exp PrimaryExp UnaryExp MulExp AddExp
%type <ast_val> RelExp EqExp LAndExp LOrExp
%type <ast_val> Decl ConstDecl ConstDef ConstInitVal ConstExp LVal
%type <ast_val> VarDecl VarDef InitVal

%type <block_items> BlockItemList
%type <const_defs> ConstDefList
%type <var_defs> VarDefList
%type <func_f_params> FuncFParams
%type <func_r_params> FuncRParams
%type <const_init_vals> ConstInitValList
%type <init_vals> InitValList
%type <array_dims> ArrayDims
%type <array_dims> FuncFParamArrayDims
%type <exps> ExpList

%type <str_val> UnaryOp BType
%type <int_val> Number

%%

// 开始符, CompUnit ::= FuncDef, 大括号后声明了解析完成后 parser 要做的事情
// 之前我们定义了 FuncDef 会返回一个 str_val, 也就是字符串指针
// 而 parser 一旦解析完 CompUnit, 就说明所有的 token 都被解析了, 即解析结束了
// 此时我们应该把 FuncDef 返回的结果收集起来, 作为 AST 传给调用 parser 的函数
// $1 指代规则里第一个符号的返回值, 也就是 FuncDef 的返回值
CompUnit
  : TopLevel {
    auto comp_unit = make_unique<CompUnitAST>();
    comp_unit->items.push_back(unique_ptr<BaseAST>($1));

    CompUnitAST* raw_ptr = comp_unit.get();
    ast = std::move(comp_unit);
    $$ = raw_ptr;
  }
  | CompUnit TopLevel {
    auto comp_unit = (CompUnitAST*)$1;
    comp_unit->items.push_back(unique_ptr<BaseAST>($2));
    $$ = comp_unit;
  }
  ;

TopLevel
  : ConstDecl {
    auto ast = new DeclAST();
    ast->kind = 0;
    ast->const_decl = unique_ptr<BaseAST>($1);
    $$ = ast;
  }

  | INT VarDefList ';' {
    auto var_decl = new VarDeclAST();
    var_decl->btype = "int";
    var_decl->var_defs =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();

    for (auto def : *$2) {
      var_decl->var_defs->emplace_back(def);
    }
    delete $2;

    auto ast = new DeclAST();
    ast->kind = 1;
    ast->var_decl = unique_ptr<BaseAST>(var_decl);
    $$ = ast;
  }

  | INT IDENT '(' ')' Block {
    auto ast = new FuncDefAST();

    auto func_type = new FuncTypeAST();
    func_type->type_name = "int";
    ast->func_type = unique_ptr<BaseAST>(func_type);

    ast->ident = *unique_ptr<string>($2);

    auto block = (BlockAST*)$5;
    block->is_func_body = true;
    ast->block = unique_ptr<BaseAST>(block);

    $$ = ast;
  }

  | INT IDENT '(' FuncFParams ')' Block {
    auto ast = new FuncDefAST();

    auto func_type = new FuncTypeAST();
    func_type->type_name = "int";
    ast->func_type = unique_ptr<BaseAST>(func_type);

    ast->ident = *unique_ptr<string>($2);

    ast->f_params =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto param : *$4) {
      ast->f_params->emplace_back(param);
    }
    delete $4;

    auto block = (BlockAST*)$6;
    block->is_func_body = true;
    ast->block = unique_ptr<BaseAST>(block);

    $$ = ast;
  }

  | VOID IDENT '(' ')' Block {
    auto ast = new FuncDefAST();

    auto func_type = new FuncTypeAST();
    func_type->type_name = "void";
    ast->func_type = unique_ptr<BaseAST>(func_type);

    ast->ident = *unique_ptr<string>($2);

    auto block = (BlockAST*)$5;
    block->is_func_body = true;
    ast->block = unique_ptr<BaseAST>(block);

    $$ = ast;
  }

  | VOID IDENT '(' FuncFParams ')' Block {
    auto ast = new FuncDefAST();

    auto func_type = new FuncTypeAST();
    func_type->type_name = "void";
    ast->func_type = unique_ptr<BaseAST>(func_type);

    ast->ident = *unique_ptr<string>($2);

    ast->f_params =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto param : *$4) {
      ast->f_params->emplace_back(param);
    }
    delete $4;

    auto block = (BlockAST*)$6;
    block->is_func_body = true;
    ast->block = unique_ptr<BaseAST>(block);

    $$ = ast;
  }
  ;

FuncFParams
  : FuncFParam {
    auto list = new std::vector<BaseAST *>();
    list->push_back($1);
    $$ = list;
  }
  | FuncFParams ',' FuncFParam {
    $1->push_back($3);
    $$ = $1;
  }
  ;

FuncFParam
  : BType IDENT {
    auto ast = new FuncFParamAST();
    ast->btype = *unique_ptr<string>($1);
    ast->ident = *unique_ptr<string>($2);
    ast->array_dims = nullptr;
    $$ = ast;
  }
  | BType IDENT FuncFParamArrayDims {
    auto ast = new FuncFParamAST();
    ast->btype = *unique_ptr<string>($1);
    ast->ident = *unique_ptr<string>($2);

    ast->array_dims =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();

    for (auto dim : *$3) {
      ast->array_dims->emplace_back(dim);
    }
    delete $3;

    $$ = ast;
  }
  ;

FuncFParamArrayDims
  : '[' ']' {
    auto list = new std::vector<BaseAST *>();
    $$ = list;
  }
  | FuncFParamArrayDims '[' ConstExp ']' {
    $1->push_back($3);
    $$ = $1;
  }
  ;

Block
  : '{' '}' {
      auto ast = new BlockAST();
      ast->block_items =
          std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
      $$ = ast;
    }
  | '{' BlockItemList '}' {
    auto ast = new BlockAST();

    ast->block_items =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto item : *$2) {
      ast->block_items->emplace_back(item);
    }
    delete $2;
    $$ = ast;
  }
  ;

BlockItemList
  : BlockItem {
    auto list = new std::vector<BaseAST *>();
    list->push_back($1);
    $$ = list;
    }
  | BlockItemList BlockItem {
    $1->push_back($2);
    $$ = $1;
  }
  ;

BlockItem
  : Decl {
    auto ast = new BlockItemAST();
    ast->kind = 0;
    ast->decl = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | Stmt {
    auto ast = new BlockItemAST();
    ast->kind = 1;
    ast->stmt = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  ;

Stmt
  : MatchedStmt { 
    auto ast = new StmtAST();
    ast->kind = 0;
    ast->matched_stmt = unique_ptr<BaseAST>($1);
    $$ = ast; 
  }
  | OpenStmt { 
    auto ast = new StmtAST();
    ast->kind = 1;
    ast->open_stmt = unique_ptr<BaseAST>($1);
    $$ = ast; 
  }
  ;

MatchedStmt
  : LVal '=' Exp ';' {
    auto ast = new MatchedStmtAST();
    ast->kind = 0;
    ast->lval = unique_ptr<BaseAST>($1);
    ast->exp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  | ';' {
    auto ast = new MatchedStmtAST();
    ast->kind = 1;
    $$ = ast;
  }
  | Exp ';' {
    auto ast = new MatchedStmtAST();
    ast->kind = 2;
    ast->exp = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | Block {
    auto ast = new MatchedStmtAST();
    ast->kind = 3;
    ast->block = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | IF '(' Exp ')' MatchedStmt ELSE MatchedStmt {
    auto ast = new MatchedStmtAST();
    ast->kind = 4;
    ast->exp = unique_ptr<BaseAST>($3);
    ast->then_stmt = unique_ptr<BaseAST>($5);
    ast->else_stmt = unique_ptr<BaseAST>($7);
    $$ = ast;
  }
  | WHILE '(' Exp ')' MatchedStmt {
    auto ast = new MatchedStmtAST();
    ast->kind = 5;
    ast->exp = unique_ptr<BaseAST>($3);
    ast->matched_stmt = unique_ptr<BaseAST>($5);
    $$ = ast;
  }
  | BREAK ';' {
    auto ast = new MatchedStmtAST();
    ast->kind = 6;
    $$ = ast;
  }
  | CONTINUE ';' {
    auto ast = new MatchedStmtAST();
    ast->kind = 7;
    $$ = ast;
  }
  | RETURN ';' {
    auto ast = new MatchedStmtAST();
    ast->kind = 8;
    $$ = ast;
  }
  | RETURN Exp ';' {
    auto ast = new MatchedStmtAST();
    ast->kind = 9;
    ast->exp = unique_ptr<BaseAST>($2);
    $$ = ast;
  }
  ;

OpenStmt 
  : IF '(' Exp ')' Stmt {
    auto ast = new OpenStmtAST();
    ast->kind = 0;
    ast->exp = unique_ptr<BaseAST>($3);
    ast->then_stmt = unique_ptr<BaseAST>($5);
    $$ = ast;
  }
  | IF '(' Exp ')' MatchedStmt ELSE OpenStmt {
    auto ast = new OpenStmtAST();
    ast->kind = 1;
    ast->exp = unique_ptr<BaseAST>($3);
    ast->then_stmt = unique_ptr<BaseAST>($5);
    ast->else_stmt = unique_ptr<BaseAST>($7);
    $$ = ast;
  }
  | WHILE '(' Exp ')' OpenStmt {
    auto ast = new OpenStmtAST();
    ast->kind = 2;
    ast->exp = unique_ptr<BaseAST>($3);
    ast->open_stmt = unique_ptr<BaseAST>($5);
    $$ = ast;
  }
  ;

Exp
  : LOrExp {
    auto ast = new ExpAST();
    ast->lorexp = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  ;

PrimaryExp
  : '(' Exp ')' {
    auto ast = new PrimaryExpAST();
    ast->kind = 0;  // ( Exp )
    ast->exp = unique_ptr<BaseAST>($2);
    $$ = ast;
  }
  | LVal {
    auto ast = new PrimaryExpAST();
    ast->kind = 1;  // LVal
    ast->lval = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | Number {
    auto ast = new PrimaryExpAST();
    ast->kind = 2;  // Number
    ast->number = $1;
    $$ = ast;
  }
  ;

Number
  : INT_CONST {
    $$ = $1;
  }
  ;

UnaryExp
  : PrimaryExp {
    auto ast = new UnaryExpAST();
    ast->kind = 0;  // PrimaryExp
    ast->primaryexp = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | IDENT '(' ')' {
    auto ast = new UnaryExpAST();
    ast->kind = 1;  
    ast->ident = *unique_ptr<string>($1);
    $$ = ast;
  }
  | IDENT '(' FuncRParams ')' {
    auto ast = new UnaryExpAST();
    ast->kind = 2;  
    ast->ident = *unique_ptr<string>($1);
    ast->r_params =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto param : *$3) {
      ast->r_params->emplace_back(param);
    }
    delete $3;
    $$ = ast;
  }
  | UnaryOp UnaryExp {
    auto ast = new UnaryExpAST();
    ast->kind = 3;  // UnaryOp UnaryExp
    ast->unaryop = *unique_ptr<string>($1);
    ast->unaryexp = unique_ptr<BaseAST>($2);
    $$ = ast;
  }
  ;

FuncRParams
  : Exp {
    auto list = new std::vector<BaseAST *>();
    list->push_back($1);
    $$ = list;
  }
  | FuncRParams ',' Exp {
    $1->push_back($3);
    $$ = $1;
  }
  ;

UnaryOp
  : '+' {
    $$ = new string("+");
  }
  | '-' {
    $$ = new string("-");
  }
  | '!' {
    $$ = new string("!");
  }
  ;

MulExp
  : UnaryExp {
    auto ast = new MulExpAST();
    ast->kind = 0;  // UnaryExp
    ast->unaryexp = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | MulExp '*' UnaryExp {
    auto ast = new MulExpAST();
    ast->kind = 1;
    ast->mulexp = unique_ptr<BaseAST>($1);
    ast->op = "*";
    ast->unaryexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  | MulExp '/' UnaryExp {
    auto ast = new MulExpAST();
    ast->kind = 1;
    ast->mulexp = unique_ptr<BaseAST>($1);
    ast->op = "/";
    ast->unaryexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  | MulExp '%' UnaryExp {
    auto ast = new MulExpAST();
    ast->kind = 1;
    ast->mulexp = unique_ptr<BaseAST>($1);
    ast->op = "%";
    ast->unaryexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  ;

AddExp
  : MulExp {
    auto ast = new AddExpAST();
    ast->kind = 0;  // MulExp
    ast->mulexp = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | AddExp '+' MulExp {
    auto ast = new AddExpAST();
    ast->kind = 1;
    ast->addexp = unique_ptr<BaseAST>($1);
    ast->op = "+";
    ast->mulexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  | AddExp '-' MulExp {
    auto ast = new AddExpAST();
    ast->kind = 1;
    ast->addexp = unique_ptr<BaseAST>($1);
    ast->op = "-";
    ast->mulexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  ;

RelExp
  : AddExp {
    auto ast = new RelExpAST();
    ast->kind = 0;  // AddExp
    ast->addexp = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | RelExp '<' AddExp {
    auto ast = new RelExpAST();
    ast->kind = 1;
    ast->relexp = unique_ptr<BaseAST>($1);
    ast->op = "<";
    ast->addexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  | RelExp '>' AddExp {
    auto ast = new RelExpAST();
    ast->kind = 1;
    ast->relexp = unique_ptr<BaseAST>($1);
    ast->op = ">";
    ast->addexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  | RelExp LE AddExp {
    auto ast = new RelExpAST();
    ast->kind = 1;
    ast->relexp = unique_ptr<BaseAST>($1);
    ast->op = "<=";
    ast->addexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  | RelExp GE AddExp {
    auto ast = new RelExpAST();
    ast->kind = 1;
    ast->relexp = unique_ptr<BaseAST>($1);
    ast->op = ">=";
    ast->addexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  ;

EqExp
  : RelExp {
    auto ast = new EqExpAST();
    ast->kind = 0;  // RelExp
    ast->relexp = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | EqExp EQ RelExp {
    auto ast = new EqExpAST();
    ast->kind = 1;
    ast->eqexp = unique_ptr<BaseAST>($1);
    ast->op = "==";
    ast->relexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  | EqExp NE RelExp {
    auto ast = new EqExpAST();
    ast->kind = 1;
    ast->eqexp = unique_ptr<BaseAST>($1);
    ast->op = "!=";
    ast->relexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  ;

LAndExp
  : EqExp {
    auto ast = new LAndExpAST();
    ast->kind = 0;  // EqExp
    ast->eqexp = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | LAndExp AND EqExp {
    auto ast = new LAndExpAST();
    ast->kind = 1;
    ast->landexp = unique_ptr<BaseAST>($1);
    ast->eqexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  ;

LOrExp
  : LAndExp {
    auto ast = new LOrExpAST();
    ast->kind = 0;  // LAndExp
    ast->landexp = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | LOrExp OR LAndExp {
    auto ast = new LOrExpAST();
    ast->kind = 1;
    ast->lorexp = unique_ptr<BaseAST>($1);
    ast->landexp = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  ;

Decl
  : ConstDecl {
    auto ast = new DeclAST();
    ast->kind = 0;
    ast->const_decl = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  | VarDecl {
    auto ast = new DeclAST();
    ast->kind = 1;
    ast->var_decl = unique_ptr<BaseAST>($1);
    $$ = ast;
  }
  ;

ConstDecl
  : CONST BType ConstDefList ';' {
    auto ast = new ConstDeclAST();
    ast->btype = *unique_ptr<string>($2);
    ast->const_defs =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto def : *$3) {
      ast->const_defs->emplace_back(def);
    }
    delete $3;
    $$ = ast;
  }
  ;

ConstDefList
  : ConstDef {
    auto list = new std::vector<BaseAST *>();
    list->push_back($1);
    $$ = list;
  }
  | ConstDefList ',' ConstDef {
    $1->push_back($3);
    $$ = $1;
  }
  ;

ConstDef
  : IDENT '=' ConstInitVal {
    auto ast = new ConstDefAST();
    ast->ident = *unique_ptr<string>($1);
    ast->array_dims =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    ast->const_init_val = std::unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  | IDENT ArrayDims '=' ConstInitVal {
    auto ast = new ConstDefAST();
    ast->ident = *unique_ptr<string>($1);
    ast->array_dims =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto dim : *$2) {
      ast->array_dims->emplace_back(dim);
    }
    delete $2;
    ast->const_init_val = std::unique_ptr<BaseAST>($4);
    $$ = ast;
  }
  ;  

ArrayDims
  : '[' ConstExp ']' {
    auto list = new std::vector<BaseAST *>();
    list->push_back($2);
    $$ = list;
  }
  | ArrayDims '[' ConstExp ']' {
    $1->push_back($3);
    $$ = $1;
  }
  ;

ConstInitVal
  : ConstExp {
    $$ = $1;
  }
  | '{' '}' {
    auto ast = new ConstInitValAST(); 
    ast->const_init_vals =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    $$ = ast;
  }
  | '{' ConstInitValList '}' {
    auto ast = new ConstInitValAST();
    ast->const_init_vals =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto const_init_val : *$2) {
      ast->const_init_vals->emplace_back(const_init_val);
    }
    delete $2;
    $$ = ast;
  }
  ;

ConstInitValList
  : ConstInitVal {
    auto list = new std::vector<BaseAST *>();
    list->push_back($1);
    $$ = list;
  }
  | ConstInitValList ',' ConstInitVal {
    $1->push_back($3);
    $$ = $1;
  }
  ;

ConstExp
  : Exp {
    $$ = $1;
  }
  ;

VarDecl
  : BType VarDefList ';' {
    auto ast = new VarDeclAST();
    ast->btype = *unique_ptr<string>($1);
    ast->var_defs =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto def : *$2) {
      ast->var_defs->emplace_back(def);
    }
    delete $2;
    $$ = ast;
  }
  ;

VarDefList
  : VarDef {
    auto list = new std::vector<BaseAST *>();
    list->push_back($1);
    $$ = list;
  }
  | VarDefList ',' VarDef {
    $1->push_back($3);
    $$ = $1;
  }
  ;

VarDef 
  : IDENT {
    auto ast = new VarDefAST();
    ast->ident = *unique_ptr<string>($1);
    ast->array_dims =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    $$ = ast;
  }
  | IDENT '=' InitVal {
    auto ast = new VarDefAST();
    ast->ident = *unique_ptr<string>($1);
    ast->array_dims =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    ast->init_val = unique_ptr<BaseAST>($3);
    $$ = ast;
  }
  | IDENT ArrayDims {
    auto ast = new VarDefAST();
    ast->ident = *unique_ptr<string>($1);
    ast->array_dims =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto init_val : *$2) {
      ast->array_dims->emplace_back(init_val);
    }
    delete $2;
    $$ = ast;
  }
  | IDENT ArrayDims '=' InitVal {
    auto ast = new VarDefAST();
    ast->ident = *unique_ptr<string>($1);
    ast->array_dims =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto init_val : *$2) {
      ast->array_dims->emplace_back(init_val);
    }
    delete $2;
    ast->init_val = unique_ptr<BaseAST>($4);
    $$ = ast;    
  }
  ;

InitVal
  : Exp {
    $$ = $1;
  }
  | '{' '}' {
    auto ast = new InitValAST();
    ast->init_vals =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    $$ = ast;
  }
  | '{' InitValList '}' {
    auto ast = new InitValAST();
    ast->init_vals =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto init_val : *$2) {
      ast->init_vals->emplace_back(init_val);
    }
    delete $2;
    $$ = ast;
  }
  ;

InitValList 
  : InitVal {
    auto list = new std::vector<BaseAST *>();
    list->push_back($1);
    $$ = list;
  }
  | InitValList ',' InitVal {
    $1->push_back($3);
    $$ = $1;
  }
  ;

BType
  : INT {
    $$ = new std::string("int");
  }
  ;

LVal
  : IDENT {
    auto ast = new LValAST();
    ast->ident = *unique_ptr<string>($1);
    $$ = ast;
  }
  | IDENT ExpList {
    auto ast = new LValAST();
    ast->ident = *unique_ptr<string>($1);
    ast->exps =
        std::make_unique<std::vector<std::unique_ptr<BaseAST>>>();
    for (auto init_val : *$2) {
      ast->exps->emplace_back(init_val);
    }
    delete $2;
    $$ = ast;
  }
  ;
  
ExpList 
  : '[' Exp ']' {
    auto list = new std::vector<BaseAST *>();
    list->push_back($2);
    $$ = list;
  }
  | ExpList '[' Exp ']' {
    $1->push_back($3);
    $$ = $1;
  }
  ;

%%

// 定义错误处理函数, 其中第二个参数是错误信息
// parser 如果发生错误 (例如输入的程序出现了语法错误), 就会调用这个函数
void yyerror(unique_ptr<BaseAST> &ast, const char *s) {
  cerr << "error: " << s << endl;
}

