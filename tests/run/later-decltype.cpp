// expect: not in the reference yet
// [dcl.type.decltype]: a decltype-specifier
int main() { int x = 2; decltype(x) y = 3; return x + y; }
