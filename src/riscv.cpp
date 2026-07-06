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
void Visit(const koopa_raw_branch_t &branch);
void Visit(const koopa_raw_jump_t &jump);

// Koopa value -> 保存该 value 结果的栈地址
unordered_map<koopa_raw_value_t, int> value_offset;
int stack_size = 0;
int cur_offset = 0;

//栈中变量上载到临时寄存器中
void LoadValue(const koopa_raw_value_t &value, const string &reg) {
  if (value->kind.tag == KOOPA_RVT_INTEGER) {
    cout << "  li " << reg << ", "
         << value->kind.data.integer.value << endl;
  } else {
    int offset = value_offset.at(value);
    if (offset >= -2048 && offset <= 2047) {
      cout << "  lw " << reg << ", " << offset << "(sp)" << endl;
    } else {
      cout << "  li t6, " << offset << endl;
      cout << "  add t6, sp, t6" << endl;
      cout << "  lw " << reg << ", 0(t6)" << endl;
    }
 }
}

//为函数分配栈空间
void AllocStack(const koopa_raw_value_t &value) {
  if (value->kind.tag == KOOPA_RVT_ALLOC ||
      value->ty->tag != KOOPA_RTT_UNIT) {
    value_offset[value] = cur_offset;
    cur_offset += 4;
  }
}

//addi中偏移量有范围限制
void AddSp(int delta) {
  if (delta >= -2048 && delta <= 2047) {
    cout << "  addi sp, sp, " << delta << endl;
  } else {
    cout << "  li t0, " << delta << endl;
    cout << "  add sp, sp, t0" << endl;
  }
}

//sw中偏移量有范围限制
void StoreToStack(const string &reg, int offset) {
  if (offset >= -2048 && offset <= 2047) {
    cout << "  sw " << reg << ", " << offset << "(sp)" << endl;
  } else {
    cout << "  li t6, " << offset << endl;
    cout << "  add t6, sp, t6" << endl;
    cout << "  sw " << reg << ", 0(t6)" << endl;
  }
}

string GetLabelName(const char *name) {
  string label(name);
  if (!label.empty() && label[0] == '%') {
    label.erase(0, 1);
  }
  return label;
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

  cout << "  .text\n";
  cout << "  .globl " << func_name << "\n";
  cout << func_name << ":\n";

  cur_offset = 0;
  value_offset.clear();

  for (size_t i = 0; i < func->bbs.len; ++i) {
    auto bb = reinterpret_cast<koopa_raw_basic_block_t>(func->bbs.buffer[i]);
    for (size_t j = 0; j < bb->insts.len; ++j) {
      auto value = reinterpret_cast<koopa_raw_value_t>(bb->insts.buffer[j]);
      AllocStack(value);
    }
  }

  stack_size = (cur_offset + 15) / 16 * 16;

  if (stack_size != 0) {
    AddSp(-stack_size);
  }

  Visit(func->bbs);
}

// 访问基本块
void Visit(const koopa_raw_basic_block_t &bb) {
  string label = GetLabelName(bb->name);

  if (label != "entry") {
    cout << label << ":" << endl;
  }

  for (size_t i = 0; i < bb->insts.len; ++i) {
    auto inst = reinterpret_cast<koopa_raw_value_t>(
        bb->insts.buffer[i]
    );
    Visit(inst);
  }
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

    case KOOPA_RVT_ALLOC:
    // 不输出指令，只是第一遍扫描时分配了栈空间
      break;

    case KOOPA_RVT_LOAD: {
      auto src = kind.data.load.src;

      LoadValue(src,"t0");
      StoreToStack("t0",value_offset.at(value));
      break;
    }

    case KOOPA_RVT_STORE: {
      auto val = kind.data.store.value;
      auto dest = kind.data.store.dest;

      LoadValue(val, "t0");
      StoreToStack("t0",value_offset.at(dest));
      break;
    }

    case KOOPA_RVT_BRANCH: 
      Visit(kind.data.branch);
      break;

    case KOOPA_RVT_JUMP:
      Visit(kind.data.jump);
      break;

    default:
      assert(false);
  }
}

// 访问 return 指令
void Visit(const koopa_raw_return_t &ret) {
  if (ret.value) {
    LoadValue(ret.value, "a0");
  }

  if (stack_size != 0) {
    AddSp(stack_size);
  }

  cout << "  ret" << endl;
}

//访问br指令
void Visit(const koopa_raw_branch_t &branch) {
  LoadValue(branch.cond, "t0");

  string true_label = GetLabelName(branch.true_bb->name);
  string false_label = GetLabelName(branch.false_bb->name);

  cout << "  bnez t0, " << true_label << endl;
  cout << "  j " << false_label << endl;
}

//访问jump指令
void Visit(const koopa_raw_jump_t &jump) {
  string target_label = GetLabelName(jump.target->name);
  cout << "  j " << target_label << endl;
}

//访问表达式指令
void Visit(const koopa_raw_value_t &value,
           const koopa_raw_binary_t &binary) {
  LoadValue(binary.lhs, "t0");
  LoadValue(binary.rhs, "t1");

  switch (binary.op) {

    case KOOPA_RBO_ADD:
      cout << "  add t0, t0, t1" << endl;
      break;

    // -x 在 Koopa 中会变成：sub 0, x
    case KOOPA_RBO_SUB:
      cout << "  sub " << "t0" << ", "
           << "t0" << ", " << "t1" << endl;
      break;
    
    case KOOPA_RBO_MUL:
      cout << "  mul " << "t0" << ", "
           << "t0" << ", " << "t1" << endl;
      break;
    
    case KOOPA_RBO_DIV:
      cout << "  div " << "t0" << ", "
           << "t0" << ", " << "t1" << endl;
      break;
    
    case KOOPA_RBO_MOD:
      cout << "  rem " << "t0" << ", "
           << "t0" << ", " << "t1" << endl;
      break;

    // !x 在 Koopa 中会变成：eq x, 0
    case KOOPA_RBO_EQ:
      // a == b：
      // 先 xor，若相同则异或结果为 0
      // 再 seqz，若为 0 则结果置为 1
      cout << "  xor " << "t0" << ", "
           << "t0" << ", " << "t1" << endl;
      cout << "  seqz " << "t0" << ", "
           << "t0" << endl;
      break;

    case KOOPA_RBO_NOT_EQ:
      // a == b：
      // 先 xor，若相同则异或结果为 0
      // 再 seqz，若为 0 则结果置为 1
      cout << "  xor " << "t0" << ", "
           << "t0" << ", " << "t1" << endl;
      cout << "  snez " << "t0" << ", "
           << "t0" << endl;
      break;

    case KOOPA_RBO_LE:
      cout << "  slt " << "t0" << ", "
           << "t1" << ", " << "t0" << endl;
      cout << "  xori " << "t0" << ", " 
           << "t0" << ", 1" << endl;
      break;

    case KOOPA_RBO_GE:
      cout << "  slt " << "t0" << ", "
           << "t0" << ", " << "t1" << endl;
      cout << "  xori " << "t0" << ", " 
           << "t0" << ", 1" << endl;
      break;

    case KOOPA_RBO_LT:
      cout << "  slt " << "t0" << ", "
           << "t0" << ", " << "t1" << endl;
      break;

    case KOOPA_RBO_GT:
      cout << "  slt " << "t0" << ", "
           << "t1" << ", " << "t0" << endl;
      break;

    case KOOPA_RBO_OR:
      cout<< "  or " << "t0" << ", " 
           << "t0" << ", " << "t1" << endl;
      break;

    case KOOPA_RBO_AND:
      cout<< "  and " << "t0" << ", " << "t0" << ", " << "t1" << endl;
      break;

    default:
      assert(false);
  }

  StoreToStack("t0",value_offset.at(value));
}

