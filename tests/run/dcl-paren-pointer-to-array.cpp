// expect: not in the reference yet
// [dcl.meaning.general]/8, [dcl.array]: a pointer to an array, declared with parentheses, is not in
// the reference yet
int main() { int x = 2; int (*p)[3] = nullptr; return x; }
