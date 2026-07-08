#include "ast.hpp"

int temp_id = 0;
int var_id = 0;
int label_id = 0;
int koopa_id = 0;
vector<unordered_map<string,Symbol>> symbol_tables;
bool block_terminated = false;
bool in_global_scope = false;
bool in_func_arg = false;
vector<string> while_entry_stack;
vector<string> while_end_stack;
