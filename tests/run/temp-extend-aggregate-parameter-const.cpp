// expect: exit 0
// [class.temporary]/6, [dcl.type.cv]/4, [dcl.init.ref]/5: the temporary a parameter's reference member binds by
// materialization is a const object, but one whose subobject it binds through a member access (S{..}.m) is not, and
// may be modified; a reference variable's const temporary in the same function is another object
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct S { M m; };
int f(T0 t) { const_cast<M&>(t.m).v = 5; return t.m.v; }
int main() {
  const T0& r = T0{M{2}};
  int k = f(T0{S{{1}}.m});
  putchar('\n');
  return k - 5 + r.m.v - 2;
}
