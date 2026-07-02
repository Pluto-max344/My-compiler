#pragma once
#include <cassert>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>

using namespace std;

extern int temp_id;

// 所有 AST 的基类
class BaseAST {
 public:
  virtual ~BaseAST() = default;

  virtual string Tokoopa() const = 0;
};

class CompUnitAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> func_def;

  string Tokoopa() const override {
    func_def->Tokoopa();
    return "";
  }
};

class FuncDefAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> func_type;
  std::string ident;
  std::unique_ptr<BaseAST> block;

  string Tokoopa() const override {
    temp_id=0;
    std::cout << "fun @" << ident << "(): ";
    func_type->Tokoopa();
    std::cout << " {" << endl;
    block->Tokoopa();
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
      std::cout << "i32";
    }
    return "";
  }
}; 

class BlockAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> stmt;

  string Tokoopa() const override {
    std::cout << "%entry:" << endl;
    stmt->Tokoopa();
    return "";
  }
};

class StmtAST : public BaseAST {
 public:
  unique_ptr<BaseAST> exp;

  string Tokoopa() const override {
    string value = exp->Tokoopa();
    cout << "  ret " << value;   
    return "";
  }
};

class ExpAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> lorexp;

 string Tokoopa() const override {
    return lorexp->Tokoopa();
 }
};

class PrimaryExpAST : public BaseAST {
 public:
  int kind;
  int number;
  unique_ptr<BaseAST> exp;

 string Tokoopa() const override {
    if(kind==0){
        return exp->Tokoopa();
    }
    else{
        return to_string(number);
    }
 }
};

class UnaryExpAST : public BaseAST {
 public:
  int kind;
  unique_ptr<BaseAST> primaryexp;
  string unaryop;
  unique_ptr<BaseAST> unaryexp;

 string Tokoopa() const override{
    if(kind==0){
        return primaryexp->Tokoopa();
    }
    else{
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
};

class LAndExpAST : public BaseAST {
 public:
  unique_ptr<BaseAST> eqexp;
  unique_ptr<BaseAST> landexp;
  string op;
  int kind;
 string Tokoopa() const override{
    if(kind==0){
      return eqexp->Tokoopa();
    }
    else{
      string lhs = landexp->Tokoopa();
      string rhs = eqexp->Tokoopa();

      string lhs_bool = "%" + to_string(temp_id++);
      cout << "  " << lhs_bool << " = ne " << lhs << ", 0" << endl;

      string rhs_bool = "%" + to_string(temp_id++);
      cout << "  " << rhs_bool << " = ne " << rhs << ", 0" << endl;

      string result = "%" + to_string(temp_id++);
      cout << "  " << result << " = and " << lhs_bool << ", " << rhs_bool << endl;

      return result;
    }
  }
};

class LOrExpAST : public BaseAST {
 public:
  unique_ptr<BaseAST> landexp;
  unique_ptr<BaseAST> lorexp;
  string op;
  int kind;
 string Tokoopa() const override{
    if(kind==0){
      return landexp->Tokoopa();
    }
    else{
      string lhs = lorexp->Tokoopa();
      string rhs = landexp->Tokoopa();

      string lhs_bool = "%" + to_string(temp_id++);
      cout << "  " << lhs_bool << " = ne " << lhs << ", 0" << endl;

      string rhs_bool = "%" + to_string(temp_id++);
      cout << "  " << rhs_bool << " = ne " << rhs << ", 0" << endl;

      string result = "%" + to_string(temp_id++);
      cout << "  " << result << " = or " << lhs_bool << ", " << rhs_bool << endl;

      return result;
    }
  }
};
