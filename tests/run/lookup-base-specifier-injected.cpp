// expect: exit 5
// [class.derived.general]/2, [class.qual]/1: a base-specifier `B::A` names the base class of `B` by
// its injected-class-name ([class.pre]/2)
struct A { int v = 2; }; struct B : A { }; struct C : B::A { int w = 3; };
int main() { C c; return c.v + c.w; }
