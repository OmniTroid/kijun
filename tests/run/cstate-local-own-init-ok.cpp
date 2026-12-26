// expect: exit 7
// [basic.scope.pdecl]/1, [basic.life]/7, [class.cdtor]/1, /3: what stays defined around a local's own
// initializer: `S s(t.f())` with another, constructed t; the address of s itself (forming a pointer to
// the object, not to a member, [basic.life]/7 allows it); `sizeof(s)`, an unevaluated operand; and a
// constructor whose mem-initializers use `this` after its own bases are constructed ([class.base.init]/18:
// `n(this->g())` runs after B's initialization, g being B's).
extern "C" int putchar(int);
struct B { int b; B() : b(2) {} int g() { return b; } };
struct S : B { int a; S* self; int n; S(int x, S* p) : B(), a(x), self(p), n(this->g()) {} int f() { return a; } };
int main() {
  S t(3, nullptr);
  S s(t.f() + static_cast<int>(sizeof(s)) - static_cast<int>(sizeof(S)), &s);
  return s.a + (s.self == &s) + s.n + (t.self == nullptr);
}
