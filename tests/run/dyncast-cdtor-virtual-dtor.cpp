// expect: exit 0
// [class.cdtor]/6 in a destructor run for a base class subobject with a shared virtual base: in B's
// destructor the shared V is part of a most derived object of class B; before, the casts find D
extern "C" int putchar(int);
struct V { virtual ~V() {} int v = 0; };
struct A : virtual V { int a = 0; };
struct B : virtual V { V* pv = nullptr; ~B(); int b = 0; };
struct D : A, B { D() { pv = static_cast<A*>(this); } int d = 0; };
B::~B() {
  putchar(dynamic_cast<B*>(pv) == this ? 'y' : 'n');
  putchar(dynamic_cast<D*>(pv) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<A*>(pv) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<void*>(pv) == static_cast<void*>(this) ? 'y' : 'n');
}
int main() { { D d; putchar(dynamic_cast<A*>(d.pv) == &d ? 'y' : 'n'); putchar(dynamic_cast<D*>(d.pv) == &d ? 'y' : 'n'); } putchar('\n'); return 0; }
