// expect: exit 0
// [class.cdtor]/4 with D : B, A: the shared V subobject's record holds V, then B, then A as each
// constructor runs for D's subobjects ([class.base.init]/15), and D for D's member's constructor and
// D's body; destruction the reverse: D's body and member, then A, then B, then V ([class.dtor]/13).
extern "C" int putchar(int);
struct V { virtual char f() { return 'v'; } virtual char g() { return 'w'; } V() { putchar(f()); } virtual ~V() { putchar(g()); } };
struct B : virtual V {
  char g() override { return 'b'; }
  B() { V* p = this; putchar(p->f()); putchar(p->g()); }
  ~B() { V* p = this; putchar(p->g()); }
};
struct A : virtual V {
  char f() override { return 'a'; }
  A() { V* p = this; putchar(p->f()); putchar(p->g()); }
  ~A() { V* p = this; putchar(p->f()); putchar(p->g()); }
};
struct M { V* p; M(V* q) : p(q) { putchar(q->f()); putchar(q->g()); } ~M() { putchar(p->f()); } };
struct D : B, A {
  M m;
  char f() override { return 'F'; }
  char g() override { return 'G'; }
  D() : m(this) { V* p = this; putchar(p->f()); }
  ~D() { V* p = this; putchar(p->g()); }
};
int main() { { D d; putchar('|'); } putchar('\n'); return 0; }
