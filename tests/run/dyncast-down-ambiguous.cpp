// expect: exit 0
// [expr.dynamic.cast]/9: G has two B subobjects (in F and in D's L); from the A in F's B, the one B derived
// from it is found by the first step, and so is G; D is not derived from it, but D is an unambiguous
// public base class of G, so the second step finds it, as it finds L and C
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct B : A { };
struct C : A { };
struct L : B { };
struct D : L, C { };
struct F : B { };
struct G : F, D { };
int main() {
  G g; A* ap = static_cast<B*>(static_cast<F*>(&g));
  putchar(dynamic_cast<B*>(ap) == static_cast<F*>(&g) ? 'y' : 'n');
  putchar(dynamic_cast<G*>(ap) == &g ? 'y' : 'n');
  putchar(dynamic_cast<D*>(ap) == static_cast<D*>(&g) ? 'y' : 'n');
  putchar(dynamic_cast<L*>(ap) == static_cast<L*>(static_cast<D*>(&g)) ? 'y' : 'n');
  putchar(dynamic_cast<C*>(ap) == static_cast<C*>(&g) ? 'y' : 'n');
  putchar(dynamic_cast<F*>(ap) == static_cast<F*>(&g) ? 'y' : 'n');
  putchar('\n'); return 0;
}
