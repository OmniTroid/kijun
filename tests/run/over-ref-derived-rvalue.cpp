// expect: exit 21
// [over.ics.ref]/1, [dcl.init.ref]/5.3: a reference to const A binds directly to the base class
// subobject of a B prvalue, a derived-to-base Conversion; a reference to const B binds it by the
// identity, which is better; A& does not bind an rvalue ([over.ics.ref]/3)
struct A { int a; };
struct B : A { int b; };
B make() { return B{}; }
int f(const A&) { return 1; }
int f(const B&) { return 2; }
int g(A&) { return 10; }
int g(const A&) { return 20; }
int main() { return f(make()) - 1 + g(make()) - 1 + 1; }
