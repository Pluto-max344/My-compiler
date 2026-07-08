#pragma once
#include <cassert>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>

using namespace std;

enum class SymbolKind {
  Const,
  Variable,
  Function,
  Array,
  ArrayParam
};

struct Symbol {
  SymbolKind kind;

  // 常量时使用
  int const_value = 0;

  // 变量时使用：对应 %a_0、@g 等
  string koopa_name;

  // 函数时使用
  string return_type;      // "int" 或 "void"
  vector<string> param_types;

  //数组时使用
  vector<int> dims;
};

extern int temp_id;
extern int koopa_id;
extern int var_id;
extern vector<unordered_map<string, Symbol>> symbol_tables;
extern bool block_terminated;
extern int label_id;
extern vector<string> while_entry_stack;
extern vector<string> while_end_stack;
extern bool in_global_scope;
extern bool in_func_arg;

inline string KoopaName(const string &ident) {
  return "@" + ident + "_" + to_string(koopa_id++);
}

inline string LabelName(const string &prefix) {
  return "%bb_" + prefix + "_" + to_string(label_id++);
}

inline string VarName(const string &ident) {
  return "%v_" + ident + "_" + to_string(var_id++);
}

inline int TotalSize(const vector<int> &dims) {
  int res = 1;
  for (int x : dims) {
    res *= x;
  }
  return res;
}

inline int BlockSize(const vector<int> &dims, int depth) {
  int res = 1;
  for (int i = depth; i < (int)dims.size(); i++) {
    res *= dims[i];
  }
  return res;
}

inline string ArrayType(const vector<int> &dims) {
  string ty = "i32";

  for (int i = (int)dims.size() - 1; i >= 0; i--) {
    ty = "[" + ty + ", " + to_string(dims[i]) + "]";
  }

  return ty;
}

inline string ArrayParamBaseType(const vector<int> &dims) {
  if (dims.empty()) {
    return "i32";
  }
  return ArrayType(dims);
}

inline string ArrayParamType(const vector<int> &dims) {
  return "*" + ArrayParamBaseType(dims);
}

inline string BuildAggregate(const vector<int> &vals,
                             const vector<int> &dims,
                             int depth,
                             int &pos) {
  string s = "{";

  if (depth == (int)dims.size() - 1) {
    for (int i = 0; i < dims[depth]; i++) {
      if (i != 0) s += ", ";
      s += to_string(vals[pos++]);
    }
  }
  else {
    for (int i = 0; i < dims[depth]; i++) {
      if (i != 0) s += ", ";
      s += BuildAggregate(vals, dims, depth + 1, pos);
    }
  }

  s += "}";
  return s;
}

inline string Aggregate(const vector<int> &vals,
                        const vector<int> &dims) {
  int pos = 0;
  return BuildAggregate(vals, dims, 0, pos);
}

inline vector<int> LinearToIndices(int linear,
                                   const vector<int> &dims) {
  vector<int> indices(dims.size());

  for (int i = (int)dims.size() - 1; i >= 0; i--) {
    indices[i] = linear % dims[i];
    linear /= dims[i];
  }

  return indices;
}

inline string ElemAddrByLinearIndex(const string &base,
                                    const vector<int> &dims,
                                    int linear) {
  vector<int> indices = LinearToIndices(linear, dims);

  string addr = base;

  for (int idx : indices) {
    string ptr = "%" + to_string(temp_id++);
    cout << "  " << ptr
         << " = getelemptr " << addr
         << ", " << idx << endl;
    addr = ptr;
  }

  return addr;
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

inline void InsertLibraryFunctions() {
  InsertSymbol("getint", {
      SymbolKind::Function,
      0,
      "@getint",
      "int",
      {},
      {}
  });

  InsertSymbol("getch", {
      SymbolKind::Function,
      0,
      "@getch",
      "int",
      {},
      {}
  });

  InsertSymbol("getarray", {
      SymbolKind::Function,
      0,
      "@getarray",
      "int",
      {"int[]"},
      {}
  });

  InsertSymbol("putint", {
      SymbolKind::Function,
      0,
      "@putint",
      "void",
      {"int"},
      {}
  });

  InsertSymbol("putch", {
      SymbolKind::Function,
      0,
      "@putch",
      "void",
      {"int"},
      {}
  });

  InsertSymbol("putarray", {
      SymbolKind::Function,
      0,
      "@putarray",
      "void",
      {"int", "int[]"},
      {}
  });

  InsertSymbol("starttime", {
      SymbolKind::Function,
      0,
      "@starttime",
      "void",
      {},
      {}
  });

  InsertSymbol("stoptime", {
      SymbolKind::Function,
      0,
      "@stoptime",
      "void",
      {},
      {}
  });
}

inline void EmitLibraryDecls() {
  cout << "decl @getint(): i32" << endl;
  cout << "decl @getch(): i32" << endl;
  cout << "decl @getarray(*i32): i32" << endl;

  cout << "decl @putint(i32)" << endl;
  cout << "decl @putch(i32)" << endl;
  cout << "decl @putarray(i32, *i32)" << endl;

  cout << "decl @starttime()" << endl;
  cout << "decl @stoptime()" << endl;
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

  virtual vector<int> CalcList(int len) const {
    assert(false);
    return {};
  }

  virtual vector<string> TokoopaList(int len) const {
    assert(false);
    return {};
  }

  virtual bool IsInitList() const {
  return false;
  }

  virtual void FlattenConstInit(const vector<int> &dims,
                                int depth,
                                vector<int> &vals) const {
    assert(false);
  }

  virtual void FlattenInit(const vector<int> &dims,
                          int depth,
                          vector<string> &vals) const {
    assert(false);
  }
};

inline void VisitWhile(const BaseAST *cond_ast,
                       const BaseAST *body_ast) {
  string entry_label = LabelName("while_entry");
  string body_label = LabelName("while_body");
  string end_label = LabelName("end");

  if (!block_terminated) {
    cout << "  jump " << entry_label << endl;
    block_terminated = true;
  }

  cout << endl << entry_label << ":" << endl;
  block_terminated = false;

  string cond = cond_ast->Tokoopa();

  if (!block_terminated) {
    cout << "  br " << cond << ", "
         << body_label << ", " << end_label << endl;
    block_terminated = true;
  }

  while_entry_stack.push_back(entry_label);
  while_end_stack.push_back(end_label);

  cout << endl << body_label << ":" << endl;
  block_terminated = false;

  body_ast->Tokoopa();

  while_entry_stack.pop_back();
  while_end_stack.pop_back();

  if (!block_terminated) {
    cout << "  jump " << entry_label << endl;
    block_terminated = true;
  }

  cout << endl << end_label << ":" << endl;
  block_terminated = false;
}

class FuncFParamAST : public BaseAST {
 public:
  string btype;
  string ident;

  // 普通形参 int x 时为空
  // 数组形参 int a[][3] 时，存 {3}
  unique_ptr<vector<unique_ptr<BaseAST>>> array_dims;

  bool IsArrayParam() const {
    return array_dims != nullptr;
  }

  vector<int> GetDims() const {
    vector<int> dims;

    if (array_dims) {
      for (const auto &e : *array_dims) {
        dims.push_back(e->Calc());
      }
    }

    return dims;
  }

  string ParamType() const {
    if (!IsArrayParam()) {
      return "i32";
    }

    vector<int> dims = GetDims();
    return ArrayParamType(dims);
  }

  string Tokoopa() const override {
    assert(false);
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

    bool old_global_scope = in_global_scope;
    in_global_scope = false;

    EnterScope();

    struct ParamInfo {
      string name;
      string ir_name;
      string type;
      bool is_array;
      vector<int> dims;
    };

    vector<ParamInfo> params;

    cout << "fun @" << ident << "(";

    if (f_params) {
      for (size_t i = 0; i < f_params->size(); i++) {
        if (i != 0) {
          cout << ", ";
        }

        auto param = static_cast<FuncFParamAST *>((*f_params)[i].get());

        ParamInfo info;
        info.name = param->ident;
        info.ir_name = VarName(param->ident);
        info.is_array = param->IsArrayParam();
        info.dims = param->GetDims();
        info.type = param->ParamType();

        params.push_back(info);

        cout << info.ir_name << ": " << info.type;
      }
    }

    cout << ")";
    string type_name = func_type->Tokoopa();
    std::cout << " {" << endl;
    cout << "%entry:" << endl;
    
    // 给每个形参分配局部变量空间
    for (const auto &param : params) {
      string addr = VarName(param.name);

      cout << "  " << addr << " = alloc " << param.type << endl;
      cout << "  store " << param.ir_name
          << ", " << addr << endl;

      if (param.is_array) {
        InsertSymbol(param.name, Symbol{
          SymbolKind::ArrayParam,
          0,
          addr,
          "",
          {},
          param.dims
        });
      }
      else {
        InsertSymbol(param.name, Symbol{
          SymbolKind::Variable,
          0,
          addr,
          "",
          {},
          {}
        });
      }
    }

    block->Tokoopa();
    if (!block_terminated) {
      if(type_name == "int"){
        cout << "  ret 0" << endl;
      }
      else{
        cout<< "  ret" << endl;
      }
    }

    ExitScope();

    in_global_scope = old_global_scope;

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
    return type_name;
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

class CompUnitAST : public BaseAST {
 public:
  // 一个编译单元中可能有多个函数定义
  vector<unique_ptr<BaseAST>> items;

  string Tokoopa() const override {
    EnterScope();
    koopa_id = 0;
    InsertLibraryFunctions(); // 先登记库函数

    // 再登记全部用户函数，但此时不要生成函数体
    for (const auto &item : items) {
      auto func = dynamic_cast<const FuncDefAST *>(item.get());

      if (func != nullptr) {
        auto type = dynamic_cast<const FuncTypeAST *>(func->func_type.get());
        Symbol sym;
        sym.kind = SymbolKind::Function;
        sym.return_type = type->type_name; 
        InsertSymbol(func->ident, sym);
      }
    }

    in_global_scope = true;

    // 在 Koopa IR 中提前声明库函数
    EmitLibraryDecls();
    cout << endl;
    
    // 先输出全部顶层全局声明
    for (const auto &item : items) {
      auto decl = dynamic_cast<const DeclAST *>(item.get());
      if (decl != nullptr) {
        decl->Tokoopa();
      }
    }

    cout << endl;

    // 再输出全部函数体
    for (const auto &item : items) {
      auto func = dynamic_cast<const FuncDefAST *>(item.get());
      if (func != nullptr) {
        func->Tokoopa();
        cout << endl;
      }
    }
    
    in_global_scope = false;

    ExitScope();
    return "";
  }
};



class BlockAST : public BaseAST {
 public:
  unique_ptr<vector<unique_ptr<BaseAST>>> block_items;
  bool is_func_body = false;

  string Tokoopa() const override {
    if (!is_func_body) {
      EnterScope();
    }
    for (const auto &item : *block_items) {
      if (block_terminated) {
        break;
      }
      item->Tokoopa();
    }
    if (!is_func_body) {
      ExitScope();
    }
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
  unique_ptr<vector<unique_ptr<BaseAST>>> array_dims;

  vector<int> GetDims() const {
    vector<int> dims;

    if (array_dims) {
      for (const auto &e : *array_dims) {
        dims.push_back(e->Calc());
      }
    }

    return dims;
  }

  string Tokoopa() const override {
    vector<int> dims = GetDims();

    // const int a = ...
    if (dims.empty()) {
      int value = const_init_val->Calc();

      InsertSymbol(ident, Symbol{
        SymbolKind::Const,
        value,
        "",
        "",
        {},
        {}
      });

      return "";
    }

    // const int arr[...] = {...}
    string ty = ArrayType(dims);

    if (in_global_scope) {
      string koopa_name = "@" + ident;

      vector<int> vals;
      const_init_val->FlattenConstInit(dims, 0, vals);

      int total = TotalSize(dims);
      while ((int)vals.size() < total) vals.push_back(0);
      if ((int)vals.size() > total) vals.resize(total);

      cout << "global " << koopa_name
           << " = alloc " << ty << ", "
           << Aggregate(vals, dims) << endl;

      InsertSymbol(ident, Symbol{
        SymbolKind::Array,
        0,
        koopa_name,
        "",
        {},
        dims
      });

      return "";
    }
    else {
      string addr = VarName(ident);
      cout << "  " << addr << " = alloc " << ty << endl;

      InsertSymbol(ident, Symbol{
        SymbolKind::Array,
        0,
        addr,
        "",
        {},
        dims
      });

      vector<int> vals;
      const_init_val->FlattenConstInit(dims, 0, vals);

      int total = TotalSize(dims);
      while ((int)vals.size() < total) vals.push_back(0);
      if ((int)vals.size() > total) vals.resize(total);

      for (int i = 0; i < total; i++) {
        string ptr = ElemAddrByLinearIndex(addr, dims, i);
        cout << "  store " << vals[i]
             << ", " << ptr << endl;
      }

      return "";
    }
  }
};

class ConstInitValAST : public BaseAST {
 public:
  unique_ptr<BaseAST> const_exp;
  unique_ptr<vector<unique_ptr<BaseAST>>> const_init_vals;

  string Tokoopa() const override {
    assert(false);
    return "";
  }

  bool IsInitList() const override {
    return const_exp == nullptr;
  }

  int Calc() const override {
    assert(const_exp);
    return const_exp->Calc();
  }

  void FlattenConstInit(const vector<int> &dims,
                        int depth,
                        vector<int> &vals) const override {
    // 标量
    if (const_exp) {
      vals.push_back(const_exp->Calc());
      return;
    }

    // 初始化列表
    int start = vals.size();
    int target = start + BlockSize(dims, depth);

    if (const_init_vals) {
      for (const auto &child : *const_init_vals) {
        if ((int)vals.size() >= target) break;

        if (!child->IsInitList()) {
          vals.push_back(child->Calc());
        }
        else {
          int cur = vals.size() - start;
          int child_depth = -1;

          for (int d = depth + 1; d < (int)dims.size(); d++) {
            if (cur % BlockSize(dims, d) == 0) {
              child_depth = d;
              break;
            }
          }

          assert(child_depth != -1);
          child->FlattenConstInit(dims, child_depth, vals);
        }
      }
    }

    while ((int)vals.size() < target) {
      vals.push_back(0);
    }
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
  unique_ptr<vector<unique_ptr<BaseAST>>> array_dims;

  vector<int> GetDims() const {
    vector<int> dims;

    if (array_dims) {
      for (const auto &e : *array_dims) {
        dims.push_back(e->Calc());
      }
    }

    return dims;
  }

  string Tokoopa() const override {
    vector<int> dims = GetDims();

    // 数组
    if (!dims.empty()) {
      string ty = ArrayType(dims);

      if (in_global_scope) {
        string koopa_name = "@" + ident;

        if (init_val) {
          vector<int> vals;
          init_val->FlattenConstInit(dims, 0, vals);

          int total = TotalSize(dims);
          while ((int)vals.size() < total) vals.push_back(0);
          if ((int)vals.size() > total) vals.resize(total);

          cout << "global " << koopa_name
               << " = alloc " << ty << ", "
               << Aggregate(vals, dims) << endl;
        }
        else {
          cout << "global " << koopa_name
               << " = alloc " << ty << ", zeroinit" << endl;
        }

        InsertSymbol(ident, Symbol{
          SymbolKind::Array,
          0,
          koopa_name,
          "",
          {},
          dims
        });

        return "";
      }
      else {
        string addr = VarName(ident);
        cout << "  " << addr << " = alloc " << ty << endl;

        InsertSymbol(ident, Symbol{
          SymbolKind::Array,
          0,
          addr,
          "",
          {},
          dims
        });

        if (init_val) {
          vector<string> vals;
          init_val->FlattenInit(dims, 0, vals);

          int total = TotalSize(dims);
          while ((int)vals.size() < total) vals.push_back("0");
          if ((int)vals.size() > total) vals.resize(total);

          for (int i = 0; i < total; i++) {
            string ptr = ElemAddrByLinearIndex(addr, dims, i);
            cout << "  store " << vals[i]
                 << ", " << ptr << endl;
          }
        }

        return "";
      }
    }

    // 普通变量
    if (in_global_scope) {
      int init_value = 0;
      if (init_val) {
        init_value = init_val->Calc();
      }

      string koopa_name = "@" + ident;

      if (init_value == 0) {
        cout << "global " << koopa_name
             << " = alloc i32, zeroinit" << endl;
      }
      else {
        cout << "global " << koopa_name
             << " = alloc i32, " << init_value << endl;
      }

      InsertSymbol(ident, Symbol{
        SymbolKind::Variable,
        0,
        koopa_name,
        "",
        {},
        {}
      });

      return "";
    }
    else {
      string addr = VarName(ident);
      cout << "  " << addr << " = alloc i32" << endl;

      InsertSymbol(ident, Symbol{
        SymbolKind::Variable,
        0,
        addr,
        "",
        {},
        {}
      });

      if (init_val) {
        string value = init_val->Tokoopa();
        cout << "  store " << value
             << ", " << addr << endl;
      }

      return "";
    }
  }
};

class InitValAST : public BaseAST {
 public:
  unique_ptr<BaseAST> exp;
  unique_ptr<vector<unique_ptr<BaseAST>>> init_vals;

  string Tokoopa() const override {
    assert(exp);
    return exp->Tokoopa();
  }

  bool IsInitList() const override {
    return exp == nullptr;
  }

  int Calc() const override {
    assert(exp);
    return exp->Calc();
  }

  void FlattenConstInit(const vector<int> &dims,
                        int depth,
                        vector<int> &vals) const override {
    // 给全局变量初始化用，必须能编译期求值
    if (exp) {
      vals.push_back(exp->Calc());
      return;
    }

    int start = vals.size();
    int target = start + BlockSize(dims, depth);

    if (init_vals) {
      for (const auto &child : *init_vals) {
        if ((int)vals.size() >= target) break;

        if (!child->IsInitList()) {
          vals.push_back(child->Calc());
        }
        else {
          int cur = vals.size() - start;
          int child_depth = -1;

          for (int d = depth + 1; d < (int)dims.size(); d++) {
            if (cur % BlockSize(dims, d) == 0) {
              child_depth = d;
              break;
            }
          }

          assert(child_depth != -1);
          child->FlattenConstInit(dims, child_depth, vals);
        }
      }
    }

    while ((int)vals.size() < target) {
      vals.push_back(0);
    }
  }

  void FlattenInit(const vector<int> &dims,
                   int depth,
                   vector<string> &vals) const override {
    // 局部数组初始化用，可以生成运行时表达式
    if (exp) {
      vals.push_back(exp->Tokoopa());
      return;
    }

    int start = vals.size();
    int target = start + BlockSize(dims, depth);

    if (init_vals) {
      for (const auto &child : *init_vals) {
        if ((int)vals.size() >= target) break;

        if (!child->IsInitList()) {
          vals.push_back(child->Tokoopa());
        }
        else {
          int cur = vals.size() - start;
          int child_depth = -1;

          for (int d = depth + 1; d < (int)dims.size(); d++) {
            if (cur % BlockSize(dims, d) == 0) {
              child_depth = d;
              break;
            }
          }

          assert(child_depth != -1);
          child->FlattenInit(dims, child_depth, vals);
        }
      }
    }

    while ((int)vals.size() < target) {
      vals.push_back("0");
    }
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
    else if (kind == 1) {
      // IDENT '(' ')'
      const Symbol &sym = FindSymbol(ident);
      assert(sym.kind == SymbolKind::Function);

      if (sym.return_type == "int") {
        string result = "%" + to_string(temp_id++);

        cout << "  " << result
            << " = call @" << ident << "()" << endl;

        return result;
      }
      else {
        cout << "  call @" << ident << "()" << endl;
        return "";
      }
    }
    else if (kind == 2) {
      // IDENT '(' FuncRParams ')'
      const Symbol &sym = FindSymbol(ident);
      assert(sym.kind == SymbolKind::Function);

      if (sym.return_type == "int") {
        string result = "%" + to_string(temp_id++);
        vector<string> param_values;

        // 第一轮：先计算所有实参
        bool old_in_func_arg = in_func_arg;
        in_func_arg = true;

        for (size_t i = 0; i < r_params->size(); i++) {
          string value = (*r_params)[i]->Tokoopa();
          param_values.push_back(value);
        }

        in_func_arg = old_in_func_arg;
        cout << "  " << result
            << " = call @" << ident << "(";

        for (size_t i = 0; i < r_params->size(); i++) {
          if (i != 0) {
            cout << ", ";
          }
          cout << param_values[i];
        }
        cout << ")" << endl;
        return result;
      }
      else {
        vector<string> param_values;

        // 第一轮：先计算所有实参
        bool old_in_func_arg = in_func_arg;
        in_func_arg = true;

        for (size_t i = 0; i < r_params->size(); i++) {
          string value = (*r_params)[i]->Tokoopa();
          param_values.push_back(value);
        }

        in_func_arg = old_in_func_arg;
        cout << "  call @" << ident << "(";

        for (size_t i = 0; i < r_params->size(); i++) {
          if (i != 0) {
            cout << ", ";
          }
          cout << param_values[i];
        }
        cout << ")" << endl;
        return "";
      }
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
    block_terminated = true;

    cout << endl << false_label << ":" << endl;
    block_terminated = false;
    cout << "  store 0, " << result_addr << endl;
    cout << "  jump " << end_label << endl;
    block_terminated = true;

    cout << endl << rhs_label << ":" << endl;
    block_terminated = false;
    string rhs = eqexp->Tokoopa();

    string rhs_bool = "%" + to_string(temp_id++);
    cout << "  " << rhs_bool << " = ne "
        << rhs << ", 0" << endl;
    cout << "  store " << rhs_bool
        << ", " << result_addr << endl;
    cout << "  jump " << end_label << endl;
    block_terminated = true;

    cout << endl << end_label << ":" << endl;
    block_terminated = false;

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
    block_terminated = true;

    cout << endl << true_label << ":" << endl;
    block_terminated = false;
    cout << "  store 1, " << result_addr << endl;
    cout << "  jump " << end_label << endl;
    block_terminated = true;

    cout << endl << rhs_label << ":" << endl;
    block_terminated = false;
    string rhs = landexp->Tokoopa();

    string rhs_bool = "%" + to_string(temp_id++);
    cout << "  " << rhs_bool << " = ne "
        << rhs << ", 0" << endl;
    cout << "  store " << rhs_bool
        << ", " << result_addr << endl;
    cout << "  jump " << end_label << endl;
    block_terminated = true;

    cout << endl << end_label << ":" << endl;
    block_terminated = false;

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
  unique_ptr<vector<unique_ptr<BaseAST>>> exps;

  int IndexCount() const {
    if (!exps) return 0;
    return exps->size();
  }

  bool IsPartialArray(const Symbol &sym) const {
    int cnt = IndexCount();

    if (sym.kind == SymbolKind::Array) {
      return cnt < (int)sym.dims.size();
    }

    if (sym.kind == SymbolKind::ArrayParam) {
      // 数组参数 int a[][3] 的 dims 是 {3}
      // 完整元素访问需要 1 + dims.size() 个下标
      return cnt < (int)sym.dims.size() + 1;
    }

    return false;
  }

  string Addr() const override {
    const Symbol &sym = FindSymbol(ident);

    if (sym.kind == SymbolKind::Variable) {
      assert(!exps || exps->empty());
      return sym.koopa_name;
    }

    if (sym.kind == SymbolKind::Array) {
      string addr = sym.koopa_name;

      if (exps) {
        for (const auto &e : *exps) {
          string index = e->Tokoopa();
          string ptr = "%" + to_string(temp_id++);

          cout << "  " << ptr
               << " = getelemptr " << addr
               << ", " << index << endl;

          addr = ptr;
        }
      }

      return addr;
    }

    if (sym.kind == SymbolKind::ArrayParam) {
      // 先 load 出形参里保存的指针
      string addr = "%" + to_string(temp_id++);
      cout << "  " << addr
           << " = load " << sym.koopa_name << endl;

      if (exps && !exps->empty()) {
        for (size_t i = 0; i < exps->size(); i++) {
          string index = (*exps)[i]->Tokoopa();
          string ptr = "%" + to_string(temp_id++);

          if (i == 0) {
            // 数组参数第一层是指针运算，用 getptr
            cout << "  " << ptr
                 << " = getptr " << addr
                 << ", " << index << endl;
          }
          else {
            // 后续层才是数组内部寻址，用 getelemptr
            cout << "  " << ptr
                 << " = getelemptr " << addr
                 << ", " << index << endl;
          }

          addr = ptr;
        }
      }

      return addr;
    }

    assert(false);
    return "";
  }

  string DecayAddrForParam() const {
    const Symbol &sym = FindSymbol(ident);

    if (sym.kind == SymbolKind::Array) {
      string addr = sym.koopa_name;

      if (exps) {
        for (const auto &e : *exps) {
          string index = e->Tokoopa();
          string ptr = "%" + to_string(temp_id++);

          cout << "  " << ptr
               << " = getelemptr " << addr
               << ", " << index << endl;

          addr = ptr;
        }
      }

      // 数组作为参数传递时，传首元素地址
      string ptr = "%" + to_string(temp_id++);
      cout << "  " << ptr
           << " = getelemptr " << addr
           << ", 0" << endl;

      return ptr;
    }

    if (sym.kind == SymbolKind::ArrayParam) {
      // 数组参数本身已经是指针，先 load 出来
      string addr = "%" + to_string(temp_id++);
      cout << "  " << addr
           << " = load " << sym.koopa_name << endl;

      if (exps && !exps->empty()) {
        for (size_t i = 0; i < exps->size(); i++) {
          string index = (*exps)[i]->Tokoopa();
          string ptr = "%" + to_string(temp_id++);

          if (i == 0) {
            cout << "  " << ptr
                 << " = getptr " << addr
                 << ", " << index << endl;
          }
          else {
            cout << "  " << ptr
                 << " = getelemptr " << addr
                 << ", " << index << endl;
          }

          addr = ptr;
        }

        // 如果是部分解引用后继续作为参数传递，需要再退化成首元素地址
        string ptr = "%" + to_string(temp_id++);
        cout << "  " << ptr
             << " = getelemptr " << addr
             << ", 0" << endl;

        return ptr;
      }

      return addr;
    }

    assert(false);
    return "";
  }

  string Tokoopa() const override {
    const Symbol &sym = FindSymbol(ident);

    if (sym.kind == SymbolKind::Const) {
      assert(!exps || exps->empty());
      return to_string(sym.const_value);
    }

    // 函数实参位置，如果是部分数组，不能 load，要传地址
    if (in_func_arg && IsPartialArray(sym)) {
      return DecayAddrForParam();
    }

    string addr = Addr();

    string result = "%" + to_string(temp_id++);
    cout << "  " << result
         << " = load " << addr << endl;

    return result;
  }

  int Calc() const override {
    const Symbol &sym = FindSymbol(ident);
    assert(sym.kind == SymbolKind::Const);
    assert(!exps || exps->empty());
    return sym.const_value;
  }
};