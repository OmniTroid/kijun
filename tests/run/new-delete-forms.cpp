// expect: exit 14
// [expr.new]/1, /24 (S63): the new-type-id and the parenthesized nofun-type-id, `::new`, direct-initialization by a
// parenthesized expression-list, value-initialization by `()` and `{}`, a const allocated type (/1's note), aggregate
// initialization; `::delete` ([expr.delete]/8: the global search)
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
struct A { int a, b; };
int main() {
  int* p = new int(3); int* q = new int(); int* r = new int{}; const int* c = new const int(1); int* pp = new (int)(2);
  S* s = ::new S(5); A* a = new A{1, 2};
  int v = *p + *q + *r + *c + *pp + s->v + a->a + a->b;
  delete p; delete q; delete r; delete c; delete pp; delete s; ::delete a;
  return v;
}
