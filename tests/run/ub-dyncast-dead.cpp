// expect: undefined: the operand of a dynamic_cast points to an object outside its lifetime that is not under construction or destruction [expr.dynamic.cast]/7, [basic.life]/7
// [expr.dynamic.cast]/7, [basic.life]/7: the operand points to an object whose lifetime has ended (its
// storage released at the end of its block)
struct A { virtual ~A() {} }; struct D : A { };
int main() { A* p; { D d; p = &d; } D* q = dynamic_cast<D*>(p); return q != nullptr; }
