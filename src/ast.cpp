#include "ast.hpp"

int temp_id = 0;
unordered_map<string,Symbol> symbol_table;
bool block_terminated = false;
