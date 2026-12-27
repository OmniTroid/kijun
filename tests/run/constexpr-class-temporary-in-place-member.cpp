// expect: exit 0
// [dcl.init.general]/15.6.1, [expr.cond]/7, [expr.comma]/1, [class.mem.general]: within a class temporary, a class
// prvalue conditional or comma initializes the member itself, as an aggregate element and as a default member
// initializer, and so does a default member initializer copying a constexpr object; and a constexpr variable
// default-initialized by such a default member initializer (S49)
struct S { int v; };
constexpr S cs{7};
struct T { S s; int w; };
struct D { S s = true ? S{1} : S{2}; S r = (S{5}, S{6}); S c = cs; };
static_assert(T{true ? S{3} : S{4}, 2}.s.v == 3 && T{(S{8}, S{9}), 1}.s.v == 9);
static_assert(D{}.s.v == 1 && D{}.r.v == 6 && D{}.c.v == 7);
constexpr D d;
static_assert(d.s.v == 1 && d.r.v == 6 && d.c.v == 7);
int main() { return d.s.v - 1; }
