// expect: exit 74
// [dcl.init.aggr]/3.1: a designator designates the non-static data member that the lookup set of
// its identifier in the class is ([class.member.lookup]): C::a, which hides A::a. The A element is
// not explicitly initialized and is initialized from its default member initializer (/6).
struct A { int a = 7; };
struct C : A { int a; };
int main() { C c{.a = 4}; return c.A::a * 10 + c.a; }
