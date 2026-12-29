// expect: exit 0
// prints m
// [stmt.dcl]/4, [basic.start.term]/4: control never passes through the declarations, so the references are never
// constructed: r's temporary is never created, and q's, created by its constant initialization ([basic.start.static]/2),
// is destroyed as if q were dynamically initialized, so never
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('S'); } ~S() { putchar('s'); } };
struct T { int v; ~T() { putchar('t'); } };
int f(bool b) {
  if (b) {
    static const S& r = S(1);
    static const T& q = T{2};
    return r.v + q.v;
  }
  return 0;
}
int main() { putchar('m'); return f(false); }
