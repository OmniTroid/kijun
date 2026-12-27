// expect: exit 3
// [basic.start.static]/2, [expr.const.init]/2, /3: a pointer read from a class temporary's member, null or pointing into
// an object with static storage duration, is constexpr-representable at namespace scope, so `q` and `r` are constant
// initialization, before the dynamic initialization of `y` (S49; before, not in the reference yet)
int a[3] = {1, 2, 3};
struct S { int* p; };
int f();
int y = f();
int* q = S{a + 2}.p;
int* r = S{&a[1]}.p + 1;
int f() { return (q == a + 2) + (r == a + 2) * 2; }
int main() { return y; }
