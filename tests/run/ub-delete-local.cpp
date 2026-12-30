// expect: undefined
// [expr.delete]/2 (S63): the operand points to an object with automatic storage duration
int main() { int x; int* p = &x; delete p; return 0; }
