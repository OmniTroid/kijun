// expect: ill-formed
// [class.mem.general]/8 (S91): a defaulted move constructor declared twice
struct S { int v = 1; S() {} S(S&&) = default; S(S&&) = default; };
int main() { return 0; }
