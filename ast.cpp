#pragma once
#include <cassert>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>

using namespace std;

// 所有 AST 的基类
class BaseAST {
 public:
  virtual ~BaseAST() = default;

  virtual void Dump() const = 0;

  virtual void Tokoopa() const = 0;
};

class CompUnitAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> func_def;

  void Dump() const override {
    std::cout << "CompUnitAST { ";
    func_def->Dump();
    std::cout << " }";
  }
  void Tokoopa() const override {
    func_def->Tokoopa();
  }
};

class FuncDefAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> func_type;
  std::string ident;
  std::unique_ptr<BaseAST> block;

  void Dump() const override {
    std::cout << "FuncDefAST { ";
    func_type->Dump();
    std::cout << ", " << ident << ", ";
    block->Dump();
    std::cout << " }";
  }
  void Tokoopa() const override {
    std::cout << "fun @" << ident << "(): ";
    func_type->Tokoopa();
    std::cout << " {" << endl;
    block->Tokoopa();
    std::cout << endl;
    std::cout << "}";
  }
};

class FuncTypeAST : public BaseAST {
 public:
  std::string type_name;
  
  void Dump() const override {
    std::cout << "FuncTypeAST { " << type_name << " }";
  }
  void Tokoopa() const override {
    if (type_name == "int"){
      std::cout << "i32";
    }
  }
}; 

class BlockAST : public BaseAST {
 public:
  std::unique_ptr<BaseAST> stmt;

  void Dump() const override {
    std::cout << "BlockAST { ";
    stmt->Dump();
    std::cout<< " }";
  }
  void Tokoopa() const override {
    std::cout << "%entry:" << endl;
    stmt->Tokoopa();
  }
};

class StmtAST : public BaseAST {
 public:
  int number;

  void Dump() const override {
    std::cout<< "StmtAST { " << number << " }";
  } 
  void Tokoopa() const override {
    std::cout << "  ret " << std::to_string(number);
  }
};





