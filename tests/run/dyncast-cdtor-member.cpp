// expect: exit 0
// [class.cdtor]/6: from a member's constructor, the enclosing object under construction is considered a
// most derived object of its class H, its bases constructed; a constructed sibling member is not under
// construction
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct B : A { };
struct M { M(A* a, A* s); };
struct H : A { B b; M m; H() : m(this, &b) {} };
M::M(A* a, A* s) {
  putchar(dynamic_cast<H*>(a) != nullptr ? 'y' : 'n');
  putchar(dynamic_cast<B*>(s) != nullptr ? 'y' : 'n');
  putchar(dynamic_cast<void*>(a) == static_cast<void*>(a) ? 'y' : 'n');
}
int main() { H h; putchar('\n'); return 0; }
