// expect: undefined: the operand of a dynamic_cast points to an object outside its lifetime that is not under construction or destruction [expr.dynamic.cast]/7, [basic.life]/7
// [expr.dynamic.cast]/7, [basic.life]/7: after its destructor finished, the storage still there: a member
// destroyed before a sibling member whose destructor casts a pointer to it
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct D : A { };
struct U { A* p = nullptr; ~U() { D* q = dynamic_cast<D*>(p); putchar(q ? 'y' : 'n'); } };
struct H { U u; D d; H() { u.p = &d; } };
int main() { { H h; } putchar('\n'); return 0; }
