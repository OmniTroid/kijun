// expect: exit 13
// [class.ctor.general]/4: const semantics are not applied on an object under construction: a constructor of a const
// object may modify it through `this` and a pointer obtained from it, also in a delegating constructor's body and in
// a function the constructor calls ([dcl.type.cv]/4 applies once the constructor of the most derived object ends)
struct S;
void g(S* p);
struct S {
  int a;
  S() : a(1) { const_cast<S*>(this)->a = 2; a = 3; }
  S(int x) : a(x) {}
  S(bool) : S(1) { a = 4; }
  S(char) : a(0) { g(this); }
};
void g(S* p) { p->a = 6; }
int main() {
  const S s;
  const S t(true);
  const S u('c');
  return s.a + t.a + u.a;
}
