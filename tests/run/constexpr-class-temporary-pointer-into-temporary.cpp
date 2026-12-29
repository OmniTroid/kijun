// expect: exit 1
// [expr.const.core]/2: a class temporary whose pointer member points into another temporary created within the
// evaluation; both temporaries' lifetimes end at the end of the full-expression, after the read (S53: the machine's
// constant mode evaluates it, NotConstant.tempPtr; before, a stop)
struct T { int v; };
struct S { const int* p; };
static_assert(*S{&static_cast<const T&>(T{1}).v}.p == 1);
enum E { e = *S{&static_cast<const T&>(T{1}).v}.p };
int main() { return e; }
