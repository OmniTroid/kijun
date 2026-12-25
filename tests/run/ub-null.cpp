// expect: undefined: indirection through a null pointer [expr.unary.op]/1
int main() { int* p = nullptr; return *p; }
