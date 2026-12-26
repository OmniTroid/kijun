// expect: undefined: the operand of a dynamic_cast points to an object outside its lifetime that is not under construction or destruction [expr.dynamic.cast]/7, [basic.life]/7
// [expr.dynamic.cast]/7, [basic.life]/7, its note: an object with static storage duration before its
// dynamic initialization (D has a constructor that is not constexpr; with the implicit one, constexpr by
// [class.default.ctor]/4, d is constant-initialized and the cast defined)
struct A { virtual ~A() {} };
struct D : A { D() {} };
void* f();
void* q = f();
D d;
void* f() { return dynamic_cast<void*>(&d); }
int main() { return q != nullptr; }
