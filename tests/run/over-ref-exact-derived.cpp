// expect: exit 12
// [over.ics.ref]/1 (example): binding B& to a B is the identity, an Exact Match, while A& binds by a
// derived-to-base Conversion
struct A { int a; };
struct B : A { int b; };
int f(A&) { return 1; }
int f(B&) { return 2; }
int main() {
  A a{};
  B b{};
  return f(a) * 10 + f(b);
}
