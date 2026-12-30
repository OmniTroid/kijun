// expect: exit 0
// [class.prop]/8, [intro.object]/13 (S68): a class with a user-provided default constructor but a trivial copy constructor that is
// not deleted (a trivial eligible constructor) and a trivial destructor is an implicit-lifetime class: implicit object creation
// creates one without running a constructor
struct S { int a, b; S() : a(7), b(8) {} };
int main() { S* s = static_cast<S*>(operator new(sizeof(S))); s->b = 2; int r = s->b; operator delete(s); return r - 2; }
