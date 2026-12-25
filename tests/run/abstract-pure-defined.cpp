// expect: exit 15
// [class.abstract]/2: a pure virtual function defined outside its class and called with a
// qualified-id ([class.virtual]/16), from the overrider and from main
struct S { virtual int f() = 0; };
int S::f() { return 7; }
struct Q : S { int f() override { return S::f() + 1; } };
int main() { Q q; S& s = q; return s.f() + q.S::f(); }
