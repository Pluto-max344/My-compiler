// 访问 raw program
#include <cassert>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "riscv.hpp"

using namespace std;

void Visit(const koopa_raw_program_t &program);
void Visit(const koopa_raw_slice_t &slice);
void Visit(const koopa_raw_function_t &func);
void Visit(const koopa_raw_basic_block_t &bb);
void Visit(const koopa_raw_value_t &value);
void Visit(const koopa_raw_value_t &value,const koopa_raw_binary_t &binary);

void Visit(const koopa_raw_return_t &ret);

// Koopa value -> 保存该 value 结果的寄存器
unordered_map<koopa_raw_value_t, string> value_reg;
unordered_map<koopa_raw_value_t, int> use_count;
vector<string> free_regs;

int reg_id = 0;

string NewReg() {
  static const string regs[] = {
      "t0", "t1", "t2", "t3", "t4", 
      "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7"
  };

  if (!free_regs.empty()) {
    string r = free_regs.back();
    free_regs.pop_back();
    return r;
  }

  // 当前 lv3 一般表达式不会特别深；
  // 如果以后表达式很深，需要用栈来保存中间结果
  assert(reg_id < 13);

  return regs[reg_id++];
}

string GetOperand(const koopa_raw_value_t &value, const string &imm_reg) {
  if (value->kind.tag == KOOPA_RVT_INTEGER) {
    int num = value->kind.data.integer.value;
    if (num == 0) return "x0";

    cout << "  li " << imm_reg << ", " << num << endl;
    return imm_reg;
  }

  return value_reg.at(value);
}

void CountUses(const koopa_raw_value_t &value) {
  const auto &kind = value->kind;

  if (kind.tag == KOOPA_RVT_BINARY) {
    auto &b = kind.data.binary;
    if (b.lhs->kind.tag != KOOPA_RVT_INTEGER) use_count[b.lhs]++;
    if (b.rhs->kind.tag != KOOPA_RVT_INTEGER) use_count[b.rhs]++;
  } else if (kind.tag == KOOPA_RVT_RETURN) {
    auto &r = kind.data.ret;
    if (r.value && r.value->kind.tag != KOOPA_RVT_INTEGER) {
      use_count[r.value]++;
    }
  }
}

void Visit(const koopa_raw_program_t &program) {
  // 执行一些其他的必要操作
  // ...
  // 访问所有全局变量
  Visit(program.values);
  // 访问所有函数
  Visit(program.funcs);
}

// 访问 raw slice
void Visit(const koopa_raw_slice_t &slice) {
  for (size_t i = 0; i < slice.len; ++i) {
    auto ptr = slice.buffer[i];
    // 根据 slice 的 kind 决定将 ptr 视作何种元素
    switch (slice.kind) {
      case KOOPA_RSIK_FUNCTION:
        // 访问函数
        Visit(reinterpret_cast<koopa_raw_function_t>(ptr));
        break;
      case KOOPA_RSIK_BASIC_BLOCK:
        // 访问基本块
        Visit(reinterpret_cast<koopa_raw_basic_block_t>(ptr));
        break;
      case KOOPA_RSIK_VALUE:
        // 访问指令
        Visit(reinterpret_cast<koopa_raw_value_t>(ptr));
        break;
      default:
        assert(false);
    }
  }
}

//访问函数
void Visit(const koopa_raw_function_t &func) {
  // Koopa 中函数名是 @main，RISC-V 中要写 main
  const char *func_name = func->name + 1;

  reg_id = 0;
  value_reg.clear();
  use_count.clear();
  free_regs.clear();

  cout << "  .text\n";
  cout << "  .globl " << func_name << "\n";
  cout << func_name << ":\n";

  for (size_t i = 0; i < func->bbs.len; ++i) {
    auto bb = reinterpret_cast<koopa_raw_basic_block_t>(func->bbs.buffer[i]);
    for (size_t j = 0; j < bb->insts.len; ++j) {
      auto value = reinterpret_cast<koopa_raw_value_t>(bb->insts.buffer[j]);
      CountUses(value);
    }
  }

  Visit(func->bbs);
}

// 访问基本块
void Visit(const koopa_raw_basic_block_t &bb) {
  // 执行一些其他的必要操作
  // ...
  // 访问所有指令
  Visit(bb->insts);
}

// 访问指令
void Visit(const koopa_raw_value_t &value) {
  const auto &kind = value->kind;

  switch (kind.tag) {
    case KOOPA_RVT_RETURN:
      Visit(kind.data.ret);
      break;

    case KOOPA_RVT_BINARY:
      Visit(value, kind.data.binary);
      break;

    default:
      assert(false);
  }
}

// 访问 return 指令
void Visit(const koopa_raw_return_t &ret) {
  if (ret.value != nullptr) {
    // ret 42
    if (ret.value->kind.tag == KOOPA_RVT_INTEGER) {
      cout << "  li a0, "
           << ret.value->kind.data.integer.value << endl;
    }
    // ret %0
    else {
      cout << "  mv a0, " << value_reg.at(ret.value) << endl;
      use_count[ret.value]--;
    }
  }
  cout << "  ret" << endl;
}

//访问表达式指令
void Visit(const koopa_raw_value_t &value,
           const koopa_raw_binary_t &binary) {
  string lhs = GetOperand(binary.lhs, "t5");
  string rhs = GetOperand(binary.rhs, "t6");

  string dst;

  if (binary.lhs->kind.tag != KOOPA_RVT_INTEGER &&
      use_count[binary.lhs] == 1) {
    dst = lhs;
  } else if (binary.rhs->kind.tag != KOOPA_RVT_INTEGER &&
            use_count[binary.rhs] == 1) {
    dst = rhs;
  } else {
    dst = NewReg();
  }

  if (binary.lhs->kind.tag != KOOPA_RVT_INTEGER) use_count[binary.lhs]--;
  if (binary.rhs->kind.tag != KOOPA_RVT_INTEGER) use_count[binary.rhs]--;

  switch (binary.op) {

    case KOOPA_RBO_ADD:
      cout << "  add " << dst << ", "
           << lhs << ", " << rhs << endl;
      break;

    // -x 在 Koopa 中会变成：sub 0, x
    case KOOPA_RBO_SUB:
      cout << "  sub " << dst << ", "
           << lhs << ", " << rhs << endl;
      break;
    
    case KOOPA_RBO_MUL:
      cout << "  mul " << dst << ", "
           << lhs << ", " << rhs << endl;
      break;
    
    case KOOPA_RBO_DIV:
      cout << "  div " << dst << ", "
           << lhs << ", " << rhs << endl;
      break;
    
    case KOOPA_RBO_MOD:
      cout << "  rem " << dst << ", "
           << lhs << ", " << rhs << endl;
      break;

    // !x 在 Koopa 中会变成：eq x, 0
    case KOOPA_RBO_EQ:
      // a == b：
      // 先 xor，若相同则异或结果为 0
      // 再 seqz，若为 0 则结果置为 1
      cout << "  xor " << dst << ", "
           << lhs << ", " << rhs << endl;
      cout << "  seqz " << dst << ", "
           << dst << endl;
      break;

    case KOOPA_RBO_NOT_EQ:
      // a == b：
      // 先 xor，若相同则异或结果为 0
      // 再 seqz，若为 0 则结果置为 1
      cout << "  xor " << dst << ", "
           << lhs << ", " << rhs << endl;
      cout << "  snez " << dst << ", "
           << dst << endl;
      break;

    case KOOPA_RBO_LE:
      cout << "  slt " << dst << ", "
           << rhs << ", " << lhs << endl;
      cout << "  xori " << dst << ", " 
           << dst << ", 1" << endl;
      break;

    case KOOPA_RBO_GE:
      cout << "  slt " << dst << ", "
           << lhs << ", " << rhs << endl;
      cout << "  xori " << dst << ", " 
           << dst << ", 1" << endl;
      break;

    case KOOPA_RBO_LT:
      cout << "  slt " << dst << ", "
           << lhs << ", " << rhs << endl;
      break;

    case KOOPA_RBO_GT:
      cout << "  slt " << dst << ", "
           << rhs << ", " << lhs << endl;
      break;

    case KOOPA_RBO_OR:
      cout<< "  or " << dst << ", " 
           << lhs << ", " << rhs << endl;
      break;

    case KOOPA_RBO_AND:
      cout<< "  and " << dst << ", " << lhs << ", " << rhs << endl;
      break;

    default:
      assert(false);
  }

  auto ReleaseIfDead = [&](const koopa_raw_value_t &v) {
    if (v->kind.tag == KOOPA_RVT_INTEGER) return;

    if (use_count[v] == 0) {
      string r = value_reg.at(v);

      // 如果这个寄存器被当前结果复用了，不能释放
      if (r != dst) {
        free_regs.push_back(r);
      }
    }
  };

  ReleaseIfDead(binary.lhs);
  ReleaseIfDead(binary.rhs);
  // 记录该 Koopa 中间值实际放在哪个寄存器中
  value_reg[value] = dst;
}
