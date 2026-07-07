#include <cassert>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <fstream>
#include <sstream>

#include "ast.hpp"
#include "riscv.hpp"
#include "koopa.h"


using namespace std;

// 声明 lexer 的输入, 以及 parser 函数
// 为什么不引用 sysy.tab.hpp 呢? 因为首先里面没有 yyin 的定义
// 其次, 因为这个文件不是我们自己写的, 而是被 Bison 生成出来的
// 你的代码编辑器/IDE 很可能找不到这个文件, 然后会给你报错 (虽然编译不会出错)
// 看起来会很烦人, 于是干脆采用这种看起来 dirty 但实际很有效的手段
extern FILE *yyin;
extern int yyparse(unique_ptr<BaseAST> &ast);

int main(int argc, const char *argv[]) {
  // 解析命令行参数. 测试脚本/评测平台要求你的编译器能接收如下参数:
  // compiler 模式 输入文件 -o 输出文件
  assert(argc == 5);
  auto mode = argv[1];
  auto input = argv[2];
  auto output = argv[4];

  // 打开输入文件, 并且指定 lexer 在解析的时候读取这个文件
  yyin = fopen(input, "r");
  assert(yyin);

  // 调用 parser 函数, parser 函数会进一步调用 lexer 解析输入文件的
  unique_ptr<BaseAST> ast;
  auto ret = yyparse(ast);
  assert(!ret);
  
  fclose(yyin);

  // 先把 AST 生成的 Koopa IR 保存到字符串中
  stringstream koopa_ss;

  // 临时把 cout 重定向到字符串流
  streambuf *old_buf = cout.rdbuf(koopa_ss.rdbuf());

  ast->Tokoopa();
  cout << endl;

  // 立刻恢复 cout
  cout.rdbuf(old_buf);

  // 得到完整的 Koopa IR 文本
  string str = koopa_ss.str();

  // 打开最终输出文件：之后生成的写到这里
  ofstream fout(output);
  assert(fout.is_open());

  // -koopa：直接输出 Koopa IR
  if (string(mode) == "-koopa") {
    fout << str;
    return 0;
  }
  
  else if(string(mode) == "-riscv"){
    // 解析字符串 str，得到 Koopa IR 程序
    koopa_program_t program;
    koopa_error_code_t koopa_ret = koopa_parse_from_string(str.c_str(), &program);
    assert(koopa_ret == KOOPA_EC_SUCCESS);

    // 创建 raw program builder
    koopa_raw_program_builder_t builder = koopa_new_raw_program_builder();

    // 将 Koopa IR 程序转换为 raw program
    koopa_raw_program_t raw = koopa_build_raw_program(builder, program);

    // 解析完成后释放 program
    koopa_delete_program(program);

    // 将 RISC-V 输出写入评测器指定文件
    streambuf *old_buf2 = cout.rdbuf(fout.rdbuf());

    Visit(raw);

    // 恢复终端输出
    cout.rdbuf(old_buf2);

    // 处理完成后释放 builder
    koopa_delete_raw_program_builder(builder);

    return 0;
  }
  assert(false);
  return 1;
}



