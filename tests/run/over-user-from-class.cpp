// expect: exit 12
// [over.ics.user], [over.best.ics.general]/6: an argument of class A converts to a parameter of an
// unrelated class B, or to a reference to const B, by the converting constructor B(const A&), a
// user-defined conversion sequence; f(B) is better than f(int)'s missing sequence and g(const B&) is
// viable ([over.match.viable]/4).
struct A { int v = 2; };
struct B { int w; B(const A& a) : w(a.v * 5) {} };
int f(B b) { return b.w; }
int f(int) { return 100; }
int g(const B& b) { return b.w / 5; }
int main() { A a; return f(a) + g(a); }
