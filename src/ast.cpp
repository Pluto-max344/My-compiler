#include "ast.hpp"

int temp_id = 0;
int var_id = 0;
int label_id = 0;
vector<unordered_map<string,Symbol>> symbol_tables;
bool block_terminated = false;
