// expect: ill-formed
// [dcl.fct.def.default]/2 (S91): a move constructor defaulted after its first declaration has the type `S(S&&)` of the
// implicitly declared one ([class.copy.ctor]/9), not `S(const S&&)`
struct S { int v = 1; S() {} S(const S&&); };
S::S(const S&&) = default;
int main() { return 0; }
