// expect: exit 1
// [dcl.init.list]/7: a constant source calling a constexpr function does not narrow if its value fits; its value is
// evaluated in the machine's constant mode (S52)
constexpr int f() { return 1; }
constexpr long g(long v) { return v - 2; }
int main() { char c{f()}; signed char d{g(1)}; return c + d + 1; }
