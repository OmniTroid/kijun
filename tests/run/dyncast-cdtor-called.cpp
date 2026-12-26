// expect: exit 0
// [class.cdtor]/6: "used in a function called (directly or indirectly) from a constructor": during B's
// constructor, the A of a D is considered part of a most derived object of class B
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct B : A { B(); };
struct D : B { };
void probe(A* a) { putchar(dynamic_cast<B*>(a) == static_cast<B*>(a) ? 'y' : 'n'); putchar(dynamic_cast<D*>(a) == nullptr ? 'y' : 'n'); }
void indirect(A* a) { probe(a); }
B::B() { indirect(this); }
int main() { D d; probe(&d); putchar(dynamic_cast<D*>(static_cast<A*>(&d)) == &d ? 'y' : 'n'); putchar('\n'); return 0; }
