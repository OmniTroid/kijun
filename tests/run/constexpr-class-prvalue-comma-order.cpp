// expect: exit 47
// [basic.start.static]/2, [dcl.init.general]/15.6.1, [expr.comma]/1: a class prvalue comma initializes the variable
// itself from its right operand; its discarded left operand, a temporary whose destruction invokes no non-constexpr
// function, is a constant expression too, so this is constant initialization (S49; before, not in the reference yet)
struct S { int v; };
struct T { S s; int w; };
int f();
int y = f();
S t = (S{3}, S{4});
T u = { (S{1}, S{7}), 2 };
int f() { return t.v * 10 + u.s.v; }
int main() { return y; }
