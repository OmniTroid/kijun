// expect: exit 173
// [class.virtual]/1: a member function that overrides a virtual one is virtual without the
// function-specifier (/2: it corresponds, [basic.scope.scope]/4); the call f() in A::g is (*this).f(), a
// virtual call ([expr.call]/2), while A::f() in A::k is qualified and is not ([class.virtual]/16)
struct A { virtual int f() { return 1; } int g() { return f(); } int k() { return this->f() + A::f(); } };
struct B : A { int f() { return 2; } };
struct C : B { int f() override final { return 5; } };
int main() { B b; C c; A& a = c; return b.g() * 10 + b.k() + a.g() * 30; }
