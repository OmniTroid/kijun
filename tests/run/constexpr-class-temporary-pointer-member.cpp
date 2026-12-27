// expect: not in the reference yet
// [expr.const.core]/2: a class temporary with a member of pointer type (MODEL.md 9.2 [I]: CScalar)
struct S { int* p; };
int g;
static_assert(S{&g}.p == &g);
int main() { return 0; }
