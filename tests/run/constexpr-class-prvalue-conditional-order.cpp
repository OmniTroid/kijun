// expect: exit 143
// [basic.start.static]/2, [dcl.init.general]/15.6.1, [expr.cond]/7: a class prvalue conditional initializes the
// variable itself, from the operand its constant condition selects, so these are constant initialization, before the
// dynamic initialization of `y`: a variable, an aggregate's member and nested conditionals (S49; before, dynamic, and
// f returned 0)
struct S { int v; };
struct T { S s; int w; };
int f();
int y = f();
S s = true ? S{1} : S{2};
S t = false ? S{3} : S{4};
T u = { true ? S{3} : S{4}, 2 };
S n = false ? S{5} : (true ? S{6} : S{7});
int f() { return s.v * 100 + t.v * 10 + u.s.v + (n.v == 6 && u.w == 2 ? 0 : 1000); }
int main() { return y; }
