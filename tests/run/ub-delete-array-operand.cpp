// expect: undefined
// [expr.delete]/1, /2, [basic.lval]/6 (S63): the array is converted to a pointer to its first element, which no non-array
// new-expression created (catalogue delete-array-operand: Clang rejects the program)
int main() { int a[2] = {1, 2}; delete a; return 0; }
