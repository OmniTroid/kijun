// expect: exit 0
// [class.cdtor]/4: during the construction and destruction of D's base class subobject B, virtual calls
// through B itself, through its virtual base class V, and from B's members' and its body run B's final
// overriders; once D's constructor body runs, calls through every base class subobject run D's
// (MODEL.md 9.1). B gets a pointer to V through A, constructed before it ([class.cdtor]/3). Output
// shows the order.
extern "C" int putchar(int);
struct V { virtual void f() { putchar('v'); } virtual ~V() {} };
struct A : virtual V { void f() override { putchar('a'); } };
struct B : virtual V {
  V* pv;
  B(V* v) : pv(v) { pv->f(); this->f(); f(); }
  void f() override { putchar('b'); }
  ~B() { pv->f(); f(); }
};
struct D : A, B {
  D() : B(static_cast<A*>(this)) { A* a = this; a->f(); B* b = this; b->f(); V* v = static_cast<A*>(this); v->f(); }
  void f() override { putchar('d'); }
  ~D() { A* a = this; a->f(); }
};
int main() { { D d; putchar('|'); } putchar('\n'); return 0; }
