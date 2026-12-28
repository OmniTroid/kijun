// expect: not in the reference yet
// [dcl.init.list]/7: a constant source calling a constexpr function does not narrow if its value fits
constexpr int f() { return 1; }
int main() { char c{f()}; return c - 1; }
