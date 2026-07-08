// 访问 raw program
#include <cassert>
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include <algorithm>

#include "riscv.hpp"

using namespace std;

void Visit(const koopa_raw_program_t &program);
void Visit(const koopa_raw_slice_t &slice);
void Visit(const koopa_raw_function_t &func);
void Visit(const koopa_raw_basic_block_t &bb);
void Visit(const koopa_raw_value_t &value);
void Visit(const koopa_raw_value_t &value,const koopa_raw_binary_t &binary);
void Visit(const koopa_raw_value_t &value,const koopa_raw_global_alloc_t &global_alloc);

void Visit(const koopa_raw_return_t &ret);
void Visit(const koopa_raw_jump_t &jump);
void Visit(const koopa_raw_value_t &value,const koopa_raw_call_t &call);
void Visit(const koopa_raw_value_t &value,
           const koopa_raw_get_ptr_t &get_ptr);
void Visit(const koopa_raw_value_t &value,
           const koopa_raw_get_elem_ptr_t &get_elem_ptr);           

int TypeSize(const koopa_raw_type_t &ty);
int GetElemSize(const koopa_raw_value_t &src);
void LoadAddrFromStack(const string &reg, int offset);
void LoadPointer(const koopa_raw_value_t &value, const string &reg);
void EmitGlobalInit(const koopa_raw_value_t &init);

// Koopa value -> 保存该 value 结果的栈地址
unordered_map<koopa_raw_value_t, int> value_offset;
unordered_map<koopa_raw_value_t, int> param_index;
int stack_size = 0;
int cur_offset = 0;
string current_func_name;
// 当前函数是否出现 call
bool need_save_ra = false;
static int branch_id = 0;

// 当前函数为保存 ra 留出的槽位；没有 call 时为 -1
int ra_offset = -1;

// 当前函数给“第 9 个及以后实参”预留的空间大小
int outgoing_arg_size = 0;

//栈中变量上载到临时寄存器中
void LoadValue(const koopa_raw_value_t &value, const string &reg) {
  //整数
  if (value->kind.tag == KOOPA_RVT_INTEGER) {
    cout << "  li " << reg << ", "
         << value->kind.data.integer.value << endl;
  } else {
    // 当前函数的形参
    if (param_index.count(value)) {
      int index = param_index.at(value);

      // 前 8 个形参来自 a0 ~ a7
      if (index < 8) {
        cout << "  mv " << reg << ", a" << index << endl;
      }
      // 第 9 个及以后形参在调用者栈帧中
      else {
        int offset = stack_size + (index - 8) * 4;

        if (offset >= -2048 && offset <= 2047) {
          cout << "  lw " << reg << ", "
              << offset << "(sp)" << endl;
        } else {
          cout << "  li t6, " << offset << endl;
          cout << "  add t6, sp, t6" << endl;
          cout << "  lw " << reg << ", 0(t6)" << endl;
        }
      }

      return;
    }
    
    //其他局部变量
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

int TypeSize(const koopa_raw_type_t &ty) {
  switch (ty->tag) {
    case KOOPA_RTT_INT32:
      return 4;

    case KOOPA_RTT_UNIT:
      return 0;

    case KOOPA_RTT_POINTER:
      return 4;

    case KOOPA_RTT_ARRAY: {
      int len = ty->data.array.len;
      auto base = ty->data.array.base;
      return len * TypeSize(base);
    }

    case KOOPA_RTT_FUNCTION:
      return 0;

    default:
      assert(false);
      return 0;
  }
}

//为函数分配栈空间
void AllocStack(const koopa_raw_value_t &value) {
  if (value->kind.tag == KOOPA_RVT_ALLOC) {
    value_offset[value] = cur_offset;

    // alloc T 的返回类型是 *T，所以真正占栈空间的是 T
    int size = TypeSize(value->ty->data.pointer.base);
    cur_offset += size;
  }
  else if (value->ty->tag != KOOPA_RTT_UNIT) {
    value_offset[value] = cur_offset;

    // getelemptr/call/binary/load 的结果本身占一个 value 槽
    // getelemptr 的结果是指针，所以这里 TypeSize(value->ty) = 4
    int size = TypeSize(value->ty);
    cur_offset += size;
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

void LoadFromStack(const string&reg, int offset) {
  if (offset >= -2048 && offset <= 2047) {
    cout << "  lw " << reg << ", " << offset << "(sp)" << endl;
  } else {
    cout << "  li t6, " << offset << endl;
    cout << "  add t6, sp, t6" << endl;
    cout << "  lw " << reg << ", 0(t6)" << endl;
  }
}

void LoadAddrFromStack(const string &reg, int offset) {
  if (offset >= -2048 && offset <= 2047) {
    cout << "  addi " << reg << ", sp, " << offset << endl;
  } else {
    cout << "  li t6, " << offset << endl;
    cout << "  add " << reg << ", sp, t6" << endl;
  }
}

void LoadPointer(const koopa_raw_value_t &value, const string &reg) {
  if (value->kind.tag == KOOPA_RVT_GLOBAL_ALLOC) {
    string name = value->name + 1;
    cout << "  la " << reg << ", " << name << endl;
  }
  else if (value->kind.tag == KOOPA_RVT_ALLOC) {
    // alloc 出来的局部对象，value 本身代表这个对象的地址
    LoadAddrFromStack(reg, value_offset.at(value));
  }
  else {
    // getelemptr 的结果、指针形参等：它们是一个“指针值”，存在栈槽/参数里
    LoadValue(value, reg);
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

  return current_func_name + "_" + label;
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
  branch_id = 0;
  // decl 的 bbs 为空，只声明、不生成汇编
  if (func->bbs.len == 0) {
    return;
  }
  // Koopa 中函数名是 @main，RISC-V 中要写 main
  const char *func_name = func->name + 1;
  current_func_name = func_name;

  cout << "  .text\n";
  cout << "  .globl " << func_name << "\n";
  cout << func_name << ":\n";

  cur_offset = 0;
  stack_size = 0;
  value_offset.clear();
  need_save_ra = false;
  ra_offset = -1;
  outgoing_arg_size = 0;

  int max_extra_args = 0;

  param_index.clear();

  for (size_t i = 0; i < func->params.len; i++) {
    auto param = reinterpret_cast<koopa_raw_value_t>(
        func->params.buffer[i]
    );

    param_index[param] = i;
  }

  for (size_t i = 0; i < func->bbs.len; ++i) {
    auto bb = reinterpret_cast<koopa_raw_basic_block_t>(func->bbs.buffer[i]);
    for (size_t j = 0; j < bb->insts.len; ++j) {
      auto value = reinterpret_cast<koopa_raw_value_t>(bb->insts.buffer[j]);
      AllocStack(value);

      if (value->kind.tag == KOOPA_RVT_CALL) {
        need_save_ra = true;

        auto call = value->kind.data.call;
        int extra_args = static_cast<int>(call.args.len) - 8;
        max_extra_args = max(max_extra_args, extra_args);
      }
    }
  }

  // S：目前已经分配出的局部 value 空间
  int local_size = cur_offset;

  // A：最多一次调用中，第 9 个及之后参数所需空间
  outgoing_arg_size = max(0, max_extra_args) * 4;

  // 因为调用参数区放在栈帧底部，
  // 所有已有局部变量槽位整体向上平移 A 字节，避免冲突
  for (auto &item : value_offset) {
    item.second += outgoing_arg_size;
  }

  // R：有 call 才保存 ra
  int ra_size = need_save_ra ? 4 : 0;

  // 向上对齐到 16 字节
  stack_size = local_size + outgoing_arg_size + ra_size;
  stack_size = (stack_size + 15) / 16 * 16;

  if (need_save_ra) {
    ra_offset = stack_size - 4;
  }

  if (stack_size != 0) {
    AddSp(-stack_size);
  }

  if (need_save_ra) {
    StoreToStack("ra", ra_offset);
  }

  Visit(func->bbs);
}

// 访问基本块
void Visit(const koopa_raw_basic_block_t &bb) {
  string raw_label = (bb->name);
  string label = GetLabelName(bb->name);

  if (raw_label != "entry") {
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

      if (src->kind.tag == KOOPA_RVT_GLOBAL_ALLOC) {
        string name = src->name + 1;
        cout << "  la t0, " << name << endl;
        cout << "  lw t0, 0(t0)" << endl;
      }
      else if (src->kind.tag == KOOPA_RVT_ALLOC) {
        // 普通局部变量：直接从它的栈槽读
        LoadFromStack("t0", value_offset.at(src));
      }
      else {
        // src 是 getelemptr 结果/指针参数：
        // 先取出指针值，再从指针指向的位置 load
        LoadValue(src, "t0");
        cout << "  lw t0, 0(t0)" << endl;
      }

      StoreToStack("t0", value_offset.at(value));
      break;
    }

    case KOOPA_RVT_STORE: {
      auto val = kind.data.store.value;
      auto dest = kind.data.store.dest;

      LoadValue(val, "t0");

      if (dest->kind.tag == KOOPA_RVT_GLOBAL_ALLOC) {
        string name = dest->name + 1;
        cout << "  la t1, " << name << endl;
        cout << "  sw t0, 0(t1)" << endl;
      }
      else if (dest->kind.tag == KOOPA_RVT_ALLOC) {
        // 普通局部变量：直接写它的栈槽
        StoreToStack("t0", value_offset.at(dest));
      }
      else {
        // dest 是 getelemptr 结果/指针参数：
        // 先取出目标地址，再 sw 到 0(地址)
        LoadValue(dest, "t1");
        cout << "  sw t0, 0(t1)" << endl;
      }

      break;
    }   

    case KOOPA_RVT_BRANCH: {
      auto branch = value->kind.data.branch;

      string false_near_label =
          current_func_name + "_branch_false_near_" + to_string(branch_id++);

      LoadValue(branch.cond, "t0");

      // 条件跳转只跳到下一小段附近标签，避免超过 RISC-V branch ±4KB 范围
      cout << "  beqz t0, " << false_near_label << "\n";

      // 真分支用 j，范围比条件分支大得多
      cout << "  j " << GetLabelName(branch.true_bb->name) << "\n";

      // 条件为假时，先落到附近标签，再用 j 跳到真正 false_bb
      cout << false_near_label << ":\n";
      cout << "  j " << GetLabelName(branch.false_bb->name) << "\n";
      break;
    }

    case KOOPA_RVT_JUMP:
      Visit(kind.data.jump);
      break;

    case KOOPA_RVT_CALL:
      Visit(value,kind.data.call);
      break;

    case KOOPA_RVT_GLOBAL_ALLOC:
      Visit(value, kind.data.global_alloc);
      break;

    case KOOPA_RVT_GET_ELEM_PTR:
      Visit(value, kind.data.get_elem_ptr);
      break;

    case KOOPA_RVT_GET_PTR:
      Visit(value, kind.data.get_ptr);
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

  // 当前函数调用过别人时，ra 曾保存在自己的栈帧里
  if (need_save_ra) {
    LoadFromStack("ra", ra_offset);
  }

  if (stack_size != 0) {
    AddSp(stack_size);
  }

  cout << "  ret" << endl;
}

//访问jump指令
void Visit(const koopa_raw_jump_t &jump) {
  string target_label = GetLabelName(jump.target->name);
  cout << "  j " << target_label << endl;
}

//访问call指令
void Visit(const koopa_raw_value_t &value,
           const koopa_raw_call_t &call) {
  for (size_t i = 0; i < call.args.len; i++) {
    auto arg = reinterpret_cast<koopa_raw_value_t>(call.args.buffer[i]);

    LoadValue(arg, "t0");

    if (i < 8) {
      cout << "  mv a" << i << ", t0" << endl;
    } else {
      StoreToStack("t0", (i - 8) * 4);
    }
  }

  string callee_name = call.callee->name + 1;
  cout << "  call " << callee_name << endl;

  // 只有 %0 = call ... 才保存 a0
  if (value->ty->tag != KOOPA_RTT_UNIT) {
    StoreToStack("a0", value_offset.at(value));
  }
}

void Visit(const koopa_raw_value_t &value,
           const koopa_raw_global_alloc_t &global_alloc) {
  // value->name 是 "@var"
  // 汇编标签中不需要 @
  string name = value->name + 1;

  cout << "  .data" << endl;
  cout << "  .globl " << name << endl;
  cout << name << ":" << endl;

  auto init = global_alloc.init;

  EmitGlobalInit(init);
}

void EmitGlobalInit(const koopa_raw_value_t &init) {
  switch (init->kind.tag) {
    case KOOPA_RVT_ZERO_INIT: {
      cout << "  .zero " << TypeSize(init->ty) << endl;
      break;
    }

    case KOOPA_RVT_INTEGER: {
      cout << "  .word "
           << init->kind.data.integer.value << endl;
      break;
    }

    case KOOPA_RVT_AGGREGATE: {
      auto elems = init->kind.data.aggregate.elems;

      for (size_t i = 0; i < elems.len; i++) {
        auto elem = reinterpret_cast<koopa_raw_value_t>(elems.buffer[i]);
        EmitGlobalInit(elem);
      }

      break;
    }

    default:
      assert(false);
  }
}

int GetElemSize(const koopa_raw_value_t &src) {
  assert(src->ty->tag == KOOPA_RTT_POINTER);

  auto base = src->ty->data.pointer.base;
  assert(base->tag == KOOPA_RTT_ARRAY);

  return TypeSize(base->data.array.base);
}

//访问getelemptr指令
void Visit(const koopa_raw_value_t &value,
           const koopa_raw_get_elem_ptr_t &get_elem_ptr) {
  auto src = get_elem_ptr.src;
  auto index = get_elem_ptr.index;

  // t0 = 数组基地址
  LoadPointer(src, "t0");

  // t1 = 下标值
  LoadValue(index, "t1");

  // t1 = index * sizeof(element)
  int elem_size = GetElemSize(src);
  cout << "  li t2, " << elem_size << endl;
  cout << "  mul t1, t1, t2" << endl;

  // t0 = 基地址 + 偏移
  cout << "  add t0, t0, t1" << endl;

  // 保存 getelemptr 的结果，也就是一个指针值
  StoreToStack("t0", value_offset.at(value));
}

int GetPtrElemSize(const koopa_raw_value_t &src) {
  assert(src->ty->tag == KOOPA_RTT_POINTER);
  return TypeSize(src->ty->data.pointer.base);
}

void Visit(const koopa_raw_value_t &value,
           const koopa_raw_get_ptr_t &get_ptr) {
  auto src = get_ptr.src;
  auto index = get_ptr.index;

  LoadPointer(src, "t0");
  LoadValue(index, "t1");

  int elem_size = GetPtrElemSize(src);

  cout << "  li t2, " << elem_size << endl;
  cout << "  mul t1, t1, t2" << endl;
  cout << "  add t0, t0, t1" << endl;

  StoreToStack("t0", value_offset.at(value));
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

