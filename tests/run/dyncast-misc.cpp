// expect: exit 0
// [expr.dynamic.cast]/2, [basic.lval]/6: the operand converted to a prvalue (an array of D decays to a
// pointer to its first element, then /4 to A*); a downcast of a pointer to an array element; the object
// of a block variable with static storage duration; in a member function's body, a complete-class
// context ([class.mem.general]/8: D complete there); a nearly empty virtual base class with its own
// record of the dynamic type (MODEL.md 14)
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct D : A { D* self() { return dynamic_cast<D*>(static_cast<A*>(this)); } A* up() { return dynamic_cast<A*>(this); } };
A* g() { static D d; return &d; }
struct NB { virtual ~NB() {} };
struct NC : virtual NB { int c = 1; };
struct ND : NC, virtual NB { int d = 2; };
int main() {
  D d[2]; A* p = dynamic_cast<A*>(d); putchar(p == static_cast<A*>(&d[0]) ? 'y' : 'n');
  A* q = d + 1; putchar(dynamic_cast<D*>(q) == &d[1] ? 'y' : 'n');
  putchar(dynamic_cast<D*>(g()) == dynamic_cast<D*>(g()) && dynamic_cast<D*>(g()) != nullptr ? 'y' : 'n');
  putchar(d[1].self() == &d[1] && d[0].up() == static_cast<A*>(&d[0]) ? 'y' : 'n');
  ND nd; NB* nb = &nd;
  putchar(dynamic_cast<void*>(nb) == static_cast<void*>(&nd) ? 'y' : 'n');
  putchar(dynamic_cast<NC*>(nb) == &nd ? 'y' : 'n');
  putchar(dynamic_cast<ND*>(nb) == &nd ? 'y' : 'n');
  putchar('\n'); return 0;
}
