// expect: exit 22
// [over.ics.rank]/4.4: the conversion of B* to A* is better than to V*, A derived from V through a
// virtual base-specifier
struct V { };
struct A : virtual V { };
struct B : A { };
int f(V*) { return 1; }
int f(A*) { return 2; }
int g(V&) { return 1; }
int g(A&) { return 2; }
int main() { B b; return f(&b) * 10 + g(b); }
