// expect: not in the reference yet
// [expr.delete] (S63): a delete-expression whose operand is a pointer to an array type
int main() { int (*p)[2] = nullptr; delete p; return 0; }
