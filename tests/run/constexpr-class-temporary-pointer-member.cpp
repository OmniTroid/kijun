// expect: exit 0
// [expr.const.core]/2: a class temporary with a member of pointer type, its value the address of an object with static
// storage duration (S49, MODEL.md 9.2: CScalar; before, not in the reference yet)
struct S { int* p; };
int g;
static_assert(S{&g}.p == &g);
int main() { return 0; }
