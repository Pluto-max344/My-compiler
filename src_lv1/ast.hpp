#pragma once
#include <cassert>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>

using namespace std;

struct Symbol {
  bool is_const;          // true 表示常量，false 表示变量
  int const_value;        // 常量值
  string koopa_name;      // 变量对应的 alloc 地址，比如 @x 或 %x
};
extern int temp_id;
extern int var_id;
extern vector<unordered_map<string, Symbol>> symbol_tables;
extern bool block_terminated;
extern int label_id;
extern vector<string> while_entry_stack;
extern vector<string> while_end_stack;

inline string LabelName(const string &prefix) {
  return "%" + prefix + "_" + to_string(label_id++);
}

inline string KoopaName(const string &ident) {
  return "@" + ident + "_" + to_string(var_id++);
}

inline void EnterScope() {
  symbol_tables.emplace_back();
}

inline void ExitScope() {
  assert(!symbol_tables.empty());
  symbol_tables.pop_back();
}

inline Symbol &FindSymbol(const string &ident) {
  for (auto it = symbol_tables.rbegin();
       it != symbol_tables.rend();
       ++it) {
    auto found = it->find(ident);
    if (found != it->end()) {
      return found->second;
    }
  }

  assert(false);
  return symbol_tables[0].begin()->second;
}

inline void InsertSymbol(const string &ident, const Symbol &symbol) {
  assert(!symbol_tables.empty());

  auto &current_scope = symbol_tables.back();
  assert(!current_scope.count(ident));

  current_scope[ident] = symbol;
}

// 所有 AST 的基类
class BaseAST {
 public:
  virtual ~BaseAST() = default;

  virtual std::string Tokoopa() const = 0;

  virtual int Calc() const {
      assert(false);
  }

  virtual string Addr() const {
    assert(false);
    return "";
  }
};

inline void VisitWhile(const BaseAST *cond_ast,
                      const BaseAST *body_ast) {
  string entry_label = LabelName("while_entry");
  string body_label = LabelName("while_body");
  string end_label = LabelName("end");

  // 当前基本块先跳到条件判断块
  cout << "  jump " << entry_label << endl;

  // 条件判断块
  cout << endl << entry_label << ":" << endl;
  string cond = cond_ast->Tokoopa();

  cout << "  br " << cond << ", "
       << body_label << ", " << end_label << endl;

  while_entry_stack.push_back(entry_label);
  while_end_stack.push_back(end_label);

  // 循环体
  cout << endl << body_label << ":" << endl;

  block_terminated = false;
  body_ast->Tokoopa();

  while_entry_stack.pop_back();
  while_end_stack.pop_back();

  // 循环体没有 return，回到条件判断
  if (!block_terminated) {
    cout << "  jump " << entry_label << endl;
  }

  // 条件为假时来到这里
  cout << endl << end_label << ":" << endl;

  // while 条件可能一开始就是假，因此 while 本身不保证终结函数
  block_terminated = false;
}

class CompUnitAST : public BaseAST {
 public:
  // 一个编译单元中可能有多个函数定义
  vector<unique_ptr<BaseAST>> func_defs;

  string Tokoopa() const override {
    EnterScope();
    // 依次输出每一个函数的 Koopa IR
    for (const auto &func_def : func_defs) {
      func_def->Tokoopa();
      cout << endl;
    }
    ExitScope();
    return "";
  }
};

class FuncDefAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> func_type;
  std::string ident;
  std::unique_ptr<BaseAST> block;
  unique_ptr<vector<unique_ptr<BaseAST>>> f_params;

  string Tokoopa() const override {
    temp_id = 0;
    var_id = 0;
    label_id = 0;
    block_terminated = false;
    while_entry_stack.clear();
    while_end_stack.clear();

    EnterScope();

    vector<string> param_names;

    std::cout << "fun @" << ident << "(";
    if(f_params){
      for (size_t i = 0; i < f_params->size(); i++) {
        if (i != 0) {
          cout << ", ";
        }
        param_names.push_back((*f_params)[i]->Tokoopa());
    }
    cout<< ")";
    func_type->Tokoopa();
    std::cout << " {" << endl;
    cout << "%entry:" << endl;
    
    // 给每个形参分配局部变量空间
    for (const auto &param_name : param_names) {
      string addr = NewVarName(param_name);

      cout << "  " << addr << " = alloc i32" << endl;
      cout << "  store %" << param_name << ", " << addr << endl;

      // 以后函数体里使用 a，实际访问的是 %a_0
      InsertSymbol(param_name, Symbol{false, 0, addr});
    }


    block->Tokoopa();
    if (!block_terminated) {
      if(func_type == "int"){
        cout << "  ret 0" << endl;
      }
      else{
        cout<< "  ret" << endl;
      }
    }

    ExitScope();

    std::cout << endl;
    std::cout << "}";

    return "";
  }
};

class FuncTypeAST : public BaseAST {
 public:
  std::string type_name;
  
  string Tokoopa() const override {
    if (type_name == "int"){
      std::cout << ": i32";
    }
    return "";
  }
}; 

class FuncFParam : public BaseAST {
 public:
  string btype;
  string ident;

  string Tokoopa() const override{
    string addr = "@" + ident;
    cout<< addr << ": i32";
    InsertSymbol(ident,Symbol{false,0,addr});
    return ident;
  }
};

class BlockAST : public BaseAST {
 public:
  unique_ptr<vector<unique_ptr<BaseAST>>> block_items;

  string Tokoopa() const override {
    EnterScope();
    for (const auto &item : *block_items) {
      if (block_terminated) {
        break;
      }
      item->Tokoopa();
    }
    ExitScope();
    return "";
  }
};

class BlockItemAST : public BaseAST {
 public:
  unique_ptr<BaseAST> stmt;
  unique_ptr<BaseAST> decl;
  int kind;

  string Tokoopa() const override {
    if(kind==0){
      decl->Tokoopa();
      return "";
    }
    else{
      stmt->Tokoopa();
      return "";
    }
  }
};

class DeclAST : public BaseAST {
 public:
  unique_ptr<BaseAST> const_decl;
  unique_ptr<BaseAST> var_decl;
  int kind;

  string Tokoopa() const override {
    if(kind==0){
      const_decl->Tokoopa();
    }
    else{
      var_decl->Tokoopa();
    }
    return "";
  }
};

class ConstDeclAST : public BaseAST {
 public:
  string btype;
  unique_ptr<vector<unique_ptr<BaseAST>>> const_defs;

  string Tokoopa() const override {
    for (const auto &def : *const_defs) {
      def->Tokoopa();
    }
    return "";
  }
};

class ConstDefAST : public BaseAST {
 public:
  string ident;
  unique_ptr<BaseAST> const_init_val;

  string Tokoopa() const override {
    int value = const_init_val->Calc();
    InsertSymbol(ident, Symbol{true,value,""});
    return "";
  }
};

class ConstInitValAST : public BaseAST {
 public:
  unique_ptr<BaseAST> const_exp;

  string Tokoopa() const override {
    assert(false);
    return "";
  }

  int Calc() const override {
    return const_exp->Calc();
  }
};

class ConstExpAST : public BaseAST {
 public:
  unique_ptr<BaseAST> exp;

  string Tokoopa() const override {
    assert(false);
    return "";
  }

  int Calc() const override {
    return exp->Calc();
  }
};

class VarDeclAST : public BaseAST {
 public:
  string btype;
  unique_ptr<vector<unique_ptr<BaseAST>>> var_defs;

  string Tokoopa() const override {
    for(const auto &def : *var_defs){
      def->Tokoopa();
    }
    return "";
  }
};
  
class VarDefAST : public BaseAST {
 public:
  unique_ptr<BaseAST> init_val;
  string ident;

  string Tokoopa() const override{
    string addr = KoopaName(ident);
    cout<< "  " << addr << " = alloc i32" << endl;

    InsertSymbol(ident,Symbol{false,0,addr});

    if(init_val){
      string value = init_val->Tokoopa();
      cout<< "  store " << value << ", " << addr << endl;
    }
    return "";
  }
};

class InitValAST : public BaseAST {
 public:
  unique_ptr<BaseAST> exp;

  string Tokoopa() const override {
    return exp->Tokoopa();
  }
};

class StmtAST : public BaseAST {
 public:
  unique_ptr<BaseAST> matched_stmt;
  unique_ptr<BaseAST> open_stmt;
  int kind;

  string Tokoopa() const override{
    if(kind == 0){
      matched_stmt->Tokoopa();
      return "";
    }
    else{
      open_stmt->Tokoopa();
      return "";
    }
  }
};

class MatchedStmtAST : public BaseAST {
 public:
  unique_ptr<BaseAST> exp;
  unique_ptr<BaseAST> lval;
  unique_ptr<BaseAST> block;
  unique_ptr<BaseAST> then_stmt;
  unique_ptr<BaseAST> else_stmt;
  unique_ptr<BaseAST> matched_stmt;

  int kind;

  string Tokoopa() const override {
    if(kind == 0){
      string value = exp->Tokoopa();
      string addr = lval->Addr();
      cout<< "  store " << value << ", " << addr << endl;
      return "";
    }
    else if(kind == 1){
      return "";
    }
    else if(kind == 2){
      exp->Tokoopa();
      return "";
    }
    else if(kind == 3){
      block->Tokoopa();
      return "";
    }
    else if(kind == 4){
      string val = exp->Tokoopa();
      string then_label = LabelName("then");
      string else_label = LabelName("else");
      string end_label = LabelName("end");

      cout<< "  br " <<  val << ", "
          << then_label << ", " << else_label << endl;

      //then基本块
      cout<< endl << then_label << ":" << endl;
      block_terminated = false;
      then_stmt->Tokoopa();
      bool then_terminated = block_terminated;

      if(!then_terminated){
        cout<< "  jump " << end_label << endl;
      }

      //else基本块
      cout<< endl << else_label << ":" <<endl;
      block_terminated = false;
      else_stmt->Tokoopa();
      bool else_terminated = block_terminated;

      if(!else_terminated){
        cout<< "  jump " << end_label << endl;
      }

      // 两边都 ret：整个 if 已经结束，不创建空 end 块
      if (then_terminated && else_terminated) {
        block_terminated = true;
        return "";
      }

      //end基本块
      cout<< endl << end_label << ":" << endl;
      block_terminated = false;
      return "";
    }
    else if(kind == 5){
      VisitWhile(exp.get(),matched_stmt.get());
      return "";
    }
    else if (kind == 6) {
      // break;
      assert(!while_end_stack.empty());

      cout << "  jump " << while_end_stack.back() << endl;
      block_terminated = true;
      return "";
    }
    else if (kind == 7) {
      // continue;
      assert(!while_entry_stack.empty());

      cout << "  jump " << while_entry_stack.back() << endl;
      block_terminated = true;
      return "";
    }
    else if(kind == 8){
      //return;
      cout<< "  ret" << endl;
      block_terminated = true;
      return "";
    }
    else{
      //return exp;
      string value = exp->Tokoopa();
      cout << "  ret " << value << endl;   
      block_terminated = true;
      return "";
    }
  }
};

class OpenStmtAST : public BaseAST {
 public:
  unique_ptr<BaseAST> exp;
  unique_ptr<BaseAST> then_stmt;
  unique_ptr<BaseAST> else_stmt;
  unique_ptr<BaseAST> open_stmt;
  int kind;

  string Tokoopa() const override {
    if (kind == 0) {
      // if (Exp) Stmt
      string val = exp->Tokoopa();
      string then_label = LabelName("then");
      string end_label = LabelName("end");

      cout << "  br " << val << ", "
          << then_label << ", " << end_label << endl;

      cout << endl << then_label << ":" << endl;
      block_terminated = false;
      then_stmt->Tokoopa();
      bool then_terminated = block_terminated;

      if (!then_terminated) {
        cout << "  jump " << end_label << endl;
      }

      cout << endl << end_label << ":" << endl;

      // 条件为假时一定会来到 end，因此整个无 else if 不算终结
      block_terminated = false;
      return "";
    }

    else if(kind == 1){
      // if (Exp) MatchedStmt else OpenStmt
      string val = exp->Tokoopa();
      string then_label = LabelName("then");
      string else_label = LabelName("else");
      string end_label = LabelName("end");

      cout << "  br " << val << ", "
          << then_label << ", " << else_label << endl;

      cout << endl << then_label << ":" << endl;
      block_terminated = false;
      then_stmt->Tokoopa();
      bool then_terminated = block_terminated;

      if (!then_terminated) {
        cout << "  jump " << end_label << endl;
      }

      cout << endl << else_label << ":" << endl;
      block_terminated = false;
      else_stmt->Tokoopa();
      bool else_terminated = block_terminated;

      if (!else_terminated) {
        cout << "  jump " << end_label << endl;
      }

      if (then_terminated && else_terminated) {
        block_terminated = true;
        return "";
      }

      cout << endl << end_label << ":" << endl;
      block_terminated = false;
      return "";
    }
    else{
      VisitWhile(exp.get(),open_stmt.get());
      return "";
    }
  }
};

class ExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> lorexp;

  string Tokoopa() const override {
    return lorexp->Tokoopa();
  }
  
  int Calc() const override {
    return lorexp->Calc();
  }
};

class PrimaryExpAST : public BaseAST {
 public:
  int kind;
  int number;
  unique_ptr<BaseAST> exp;
  unique_ptr<BaseAST> lval;

  string Tokoopa() const override {
    if(kind==0){
      return exp->Tokoopa();
    }
    else if(kind==1){
      return lval->Tokoopa();
    }
    else{
      return to_string(number);
    }
    assert(false);
    return "";
  }

  int Calc() const override {
    if(kind==0){
      return exp->Calc();
    }
    else if(kind==1){
      return lval->Calc();
    }
    else{
      return number;
    }
    assert(false);
    return 0;
  }
};

class UnaryExpAST : public BaseAST {
 public:
  int kind;
  unique_ptr<BaseAST> primaryexp;
  string unaryop;
  unique_ptr<BaseAST> unaryexp;
  string ident;
  unique_ptr<vector<unique_ptr<BaseAST>>> r_params;

  string Tokoopa() const override{
    if(kind==0){
      //primaryexp
      return primaryexp->Tokoopa();
    }
    else if(kind == 1){
      //ident()
      cout<< "  call @" << ident << "()" << endl;
    }
    else if(kind == 2){
      //ident(func_r_params)
      cout<< "  call @" << ident << "(" ;
      for (size_t i = 0; i < r_params->size(); i++) {
        if (i != 0) {
          cout << ", ";
        }
        (*r_params)[i]->Tokoopa();
      }
      cout<< ")" << endl;
    }
    else{
      //unaryop unaryexp
      string operand = unaryexp->Tokoopa();
      if(unaryop=="+"){
        return operand;
      }
      string result = "%" + to_string(temp_id++);
      if(unaryop=="-"){
        cout<< "  " << result << " = sub 0, " << operand <<endl; 
        return result;
      }
      if(unaryop=="!"){
        cout << "  " << result << " = eq " << operand << ", 0" << endl;
        return result;
      }
      assert(false);
      return "";
    }
  }

  int Calc() const override {
    if(kind==0){
        return primaryexp->Calc();
    }
    int operand = unaryexp->Calc();
    if(unaryop=="+")
        return operand;
    if(unaryop=="-")
        return -operand;
    if(unaryop=="!")
        return !operand;
    assert(false);
}
};

class MulExpAST : public BaseAST {
 public:
  unique_ptr<BaseAST> mulexp;
  unique_ptr<BaseAST> unaryexp;
  string op;
  int kind;

  string Tokoopa() const override{
    if(kind==0){
      return unaryexp->Tokoopa();
    }
    else{
      string lhs = mulexp->Tokoopa();
      string rhs = unaryexp->Tokoopa();
      string result = "%" + to_string(temp_id++);
      if(op=="*"){
        cout<< "  " << result << " = mul " << lhs << ", " << rhs <<endl;
        return result;
      }
      if(op=="/"){
        cout<< "  " << result << " = div " << lhs << ", " << rhs <<endl;
        return result;
      }
      if(op=="%"){
        cout<< "  " << result << " = mod " << lhs << ", " << rhs <<endl;
        return result;
      }
      assert(false);
      return "";
    }
  }

  int Calc() const override {
    if(kind==0)
        return unaryexp->Calc();

    int lhs=mulexp->Calc();
    int rhs=unaryexp->Calc();
    if(op=="*")
        return lhs*rhs;
    if(op=="/")
        return lhs/rhs;
    if(op=="%")
        return lhs%rhs;
    assert(false);
  }
};

class AddExpAST : public BaseAST {
 public:
  unique_ptr<BaseAST> mulexp;
  string op;
  unique_ptr<BaseAST> addexp;
  int kind;

  string Tokoopa() const override{
    if(kind==0){
      return mulexp->Tokoopa();
    }
    else{
      string lhs = addexp->Tokoopa();
      string rhs = mulexp->Tokoopa();
      string result = "%" + to_string(temp_id++);
      if(op=="+"){
        cout<< "  " << result <<" = add " << lhs << ", " << rhs << endl;
        return result;
      }
      if(op=="-"){
        cout<< "  " << result <<" = sub " << lhs << ", " << rhs << endl;
        return result;
      }
      assert(false);
      return "";
    }
  }

  int Calc() const override {
    if(kind==0){
        return mulexp->Calc();
    }
    int lhs = addexp->Calc();
    int rhs = mulexp->Calc();
    if(op=="+")
        return lhs+rhs;
    if(op=="-")
        return lhs-rhs;
    assert(false);
  }
};

class RelExpAST : public BaseAST {
 public:
  unique_ptr<BaseAST> addexp;
  unique_ptr<BaseAST> relexp;
  string op;
  int kind;

  string Tokoopa() const override{
    if(kind==0){
      return addexp->Tokoopa();
    }
    else{
      string lhs = relexp->Tokoopa();
      string rhs = addexp->Tokoopa();
      string result = "%" + to_string(temp_id++);
      if(op=="<"){
        cout<< "  " << result <<" = lt " << lhs << ", " << rhs << endl;
        return result;
      }
      if(op==">"){
        cout<< "  " << result <<" = gt " << lhs << ", " << rhs << endl;
        return result;
      }
      if(op=="<="){
        cout<< "  " << result <<" = le " << lhs << ", " << rhs << endl;
        return result;
      }
      if(op==">="){
        cout<< "  " << result <<" = ge " << lhs << ", " << rhs << endl;
        return result;
      }
      assert(false);
      return "";
    }
  }

  int Calc() const override {
    if(kind==0){
      return addexp->Calc();
    }
    else{
      int lhs = relexp->Calc();
      int rhs = addexp->Calc();
      if(op=="<"){
        return lhs<rhs;
      }
      if(op==">"){
        return lhs>rhs;
      }
      if(op=="<="){
        return lhs<=rhs;
      }
      if(op==">="){
        return lhs>=rhs;
      }
      assert(false);
    }
  }
};

class EqExpAST : public BaseAST {
 public:
  unique_ptr<BaseAST> eqexp;
  unique_ptr<BaseAST> relexp;
  string op;
  int kind;

  string Tokoopa() const override{
    if(kind==0){
      return relexp->Tokoopa();
    }
    else{
      string lhs = eqexp->Tokoopa();
      string rhs = relexp->Tokoopa();
      string result = "%" + to_string(temp_id++);
      if(op=="=="){
        cout<< "  " << result <<" = eq " << lhs << ", " << rhs << endl;
        return result;
      }
      if(op=="!="){
        cout<< "  " << result <<" = ne " << lhs << ", " << rhs << endl;
        return result;
      }
      assert(false);
      return "";
    }
  }

  int Calc() const override {
    if(kind==0){
      return relexp->Calc();
    }
    else{
      int lhs = eqexp->Calc();
      int rhs = relexp->Calc(); 
      if(op=="=="){
        return lhs==rhs;
      }
      if(op=="!="){
        return lhs!=rhs;
      }
      assert(false);
    }
  }
};

class LAndExpAST : public BaseAST {
 public:
  unique_ptr<BaseAST> eqexp;
  unique_ptr<BaseAST> landexp;
  string op;
  int kind;

  string Tokoopa() const override {
    if (kind == 0) {
      return eqexp->Tokoopa();
    }

    string lhs = landexp->Tokoopa();

    string rhs_label = LabelName("land_rhs");
    string false_label = LabelName("land_false");
    string end_label = LabelName("land_end");

    string result_addr = "%land_" + to_string(temp_id++);
    cout << "  " << result_addr << " = alloc i32" << endl;

    cout << "  br " << lhs << ", "
        << rhs_label << ", " << false_label << endl;

    cout << endl << false_label << ":" << endl;
    cout << "  store 0, " << result_addr << endl;
    cout << "  jump " << end_label << endl;

    cout << endl << rhs_label << ":" << endl;
    string rhs = eqexp->Tokoopa();

    string rhs_bool = "%" + to_string(temp_id++);
    cout << "  " << rhs_bool << " = ne "
        << rhs << ", 0" << endl;
    cout << "  store " << rhs_bool
        << ", " << result_addr << endl;
    cout << "  jump " << end_label << endl;

    cout << endl << end_label << ":" << endl;

    string result = "%" + to_string(temp_id++);
    cout << "  " << result
        << " = load " << result_addr << endl;

    return result;
  }

  int Calc() const override {
    if(kind==0){
      return eqexp->Calc();
    }
    else{
      int lhs = landexp->Calc();
      if (lhs == 0) {
        return 0;
      }
      return eqexp->Calc() != 0;
    }
  }
};

class LOrExpAST : public BaseAST {
 public:
  unique_ptr<BaseAST> landexp;
  unique_ptr<BaseAST> lorexp;
  string op;
  int kind;

  string Tokoopa() const override {
    if (kind == 0) {
      return landexp->Tokoopa();
    }

    string lhs = lorexp->Tokoopa();

    string true_label = LabelName("lor_true");
    string rhs_label = LabelName("lor_rhs");
    string end_label = LabelName("lor_end");

    string result_addr = "%lor_" + to_string(temp_id++);
    cout << "  " << result_addr << " = alloc i32" << endl;

    cout << "  br " << lhs << ", "
        << true_label << ", " << rhs_label << endl;

    cout << endl << true_label << ":" << endl;
    cout << "  store 1, " << result_addr << endl;
    cout << "  jump " << end_label << endl;

    cout << endl << rhs_label << ":" << endl;
    string rhs = landexp->Tokoopa();

    string rhs_bool = "%" + to_string(temp_id++);
    cout << "  " << rhs_bool << " = ne "
        << rhs << ", 0" << endl;
    cout << "  store " << rhs_bool
        << ", " << result_addr << endl;
    cout << "  jump " << end_label << endl;

    cout << endl << end_label << ":" << endl;

    string result = "%" + to_string(temp_id++);
    cout << "  " << result
        << " = load " << result_addr << endl;

    return result;
  }

  int Calc() const override{
    if(kind==0){
      return landexp->Calc();
    }
    else{
      int lhs = lorexp->Calc();
      if (lhs != 0) {
        return 1;
      }
      return landexp->Calc() != 0;
    }
  }
};

class LValAST : public BaseAST {
 public:
  string ident;
  
  string Tokoopa() const override {
    const Symbol &sym = FindSymbol(ident);

    if (sym.is_const) {
      return to_string(sym.const_value);
    }

    string result = "%" + to_string(temp_id++);
    cout << "  " << result
        << " = load " << sym.koopa_name << endl;
    return result;
  }

  int Calc() const override {
    const Symbol &sym = FindSymbol(ident);
    assert(sym.is_const);
    return sym.const_value;
  }

  string Addr() const override {
    const Symbol &sym = FindSymbol(ident);
    assert(!sym.is_const);
    return sym.koopa_name;
  }
};
