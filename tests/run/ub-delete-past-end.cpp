// expect: undefined
// [expr.delete]/2 (S63): the operand points past the end of the object created
int main() { int* p = new int; delete (p + 1); return 0; }
