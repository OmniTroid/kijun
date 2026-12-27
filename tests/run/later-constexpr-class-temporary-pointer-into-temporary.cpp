// expect: not in the reference yet
// [expr.const.core]/2: a class temporary whose pointer member points into another temporary created within the
// evaluation (MODEL.md 9.2 [I]: CScalar represents pointers into other roots only; NotConstant.tempPtr)
struct T { int v; };
struct S { const int* p; };
static_assert(*S{&static_cast<const T&>(T{1}).v}.p == 1);
int main() { return 0; }
